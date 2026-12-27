/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_pair.h"

#include "cp_crypto.h"
#include "cp_tlv8.h"

#include <stdio.h>
#include <string.h>

#define SETUP_CODE "3939" /* the same in every CarPlay receiver */
#define REFUSED 2         /* "authentication" */
#define RECORD_MAX 0x4000

static void refuse(cp_buf *out, uint8_t state, const char *step, const char *why) {
    const uint8_t code = REFUSED;
    fprintf(stderr, "[cp] %s: %s\n", step, why);
    cp_buf_clear(out);
    cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
    cp_tlv8_put(out, CP_TLV_ERROR, &code, 1);
}

static uint8_t state_of(const uint8_t *body, size_t len) {
    cp_buf v = {0};
    uint8_t state = cp_tlv8_get(&v, body, len, CP_TLV_STATE) && v.len ? v.data[0] : 0;
    cp_buf_free(&v);
    return state;
}

/* A message inside the encrypted item of another one. */
static bool open_inner(cp_buf *inner, const uint8_t key[32], const char *label, const cp_buf *sealed) {
    uint8_t nonce[12];
    cp_buf_clear(inner);
    if (sealed->len < CP_TAG_LEN) return false;
    cp_nonce_label(nonce, label);
    cp_buf_grow(inner, sealed->len);
    inner->len = sealed->len - CP_TAG_LEN;
    return cp_chacha_open(inner->data, key, nonce, sealed->data, sealed->len, NULL, 0);
}

static void put_inner(cp_buf *out, const uint8_t key[32], const char *label, const cp_buf *inner) {
    uint8_t nonce[12];
    cp_buf sealed = {0};
    cp_nonce_label(nonce, label);
    cp_buf_grow(&sealed, inner->len + CP_TAG_LEN);
    cp_chacha_seal(sealed.data, key, nonce, inner->data, inner->len, NULL, 0);
    cp_tlv8_put(out, CP_TLV_ENCRYPTED_DATA, sealed.data, sealed.len);
    cp_buf_free(&sealed);
}

static void join(cp_buf *out, const cp_part *parts) {
    cp_buf_clear(out);
    for (; parts->data; parts++) cp_buf_put(out, parts->data, parts->len);
}

/* --- pair-setup --- */

static void setup_first(cp_pair_setup *s, cp_buf *out) {
    const uint8_t state = 2;
    cp_srp_start(&s->srp, "Pair-Setup", SETUP_CODE);
    s->started = true;
    cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
    cp_tlv8_put(out, CP_TLV_PUBLIC_KEY, s->srp.pub, CP_SRP_LEN);
    cp_tlv8_put(out, CP_TLV_SALT, s->srp.salt, sizeof(s->srp.salt));
}

static void setup_second(cp_pair_setup *s, const uint8_t *body, size_t len, cp_buf *out) {
    const uint8_t state = 4;
    uint8_t key[64], ours[64];
    cp_buf pub = {0}, proof = {0};
    if (!s->started || !cp_tlv8_get(&pub, body, len, CP_TLV_PUBLIC_KEY) ||
        !cp_tlv8_get(&proof, body, len, CP_TLV_PROOF)) {
        refuse(out, state, "pair-setup", "the second step came first, or without key and proof");
    } else if (!cp_srp_verify(&s->srp, pub.data, pub.len, proof.data, proof.len, key, ours)) {
        refuse(out, state, "pair-setup", "the phone's proof doesn't match");
    } else {
        memcpy(s->session_key, key, sizeof(key));
        s->have_key = true;
        cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
        cp_tlv8_put(out, CP_TLV_PROOF, ours, sizeof(ours));
    }
    cp_wipe(key, sizeof(key));
    cp_buf_free(&pub);
    cp_buf_free(&proof);
}

static void setup_third(cp_pair_setup *s, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                        cp_buf *out) {
    const uint8_t state = 6;
    uint8_t key[32], sign[32], sig[64];
    char phone[CP_PHONE_ID_MAX + 1] = "";
    cp_buf sealed = {0}, inner = {0}, name = {0}, pub = {0}, their_sig = {0}, text = {0};
    if (!s->have_key || !cp_tlv8_get(&sealed, body, len, CP_TLV_ENCRYPTED_DATA)) {
        refuse(out, 6, "pair-setup", "the third step came too early, or without data");
        goto done;
    }
    cp_hkdf_sha512(key, s->session_key, 64, "Pair-Setup-Encrypt-Salt", "Pair-Setup-Encrypt-Info");
    if (!open_inner(&inner, key, "PS-Msg05", &sealed)) {
        refuse(out, 5, "pair-setup", "the third step can't be decrypted");
        goto done;
    }
    if (!cp_tlv8_get(&name, inner.data, inner.len, CP_TLV_IDENTIFIER) ||
        !cp_tlv8_get(&pub, inner.data, inner.len, CP_TLV_PUBLIC_KEY) ||
        !cp_tlv8_get(&their_sig, inner.data, inner.len, CP_TLV_SIGNATURE)) {
        refuse(out, 6, "pair-setup", "the third step lacks a name, key or signature");
        goto done;
    }
    cp_hkdf_sha512(sign, s->session_key, 64, "Pair-Setup-Controller-Sign-Salt", "Pair-Setup-Controller-Sign-Info");
    join(&text, (cp_part[]){{sign, 32}, {name.data, name.len}, {pub.data, pub.len}, {0}});
    if (!cp_ed25519_verify(pub.data, pub.len, text.data, text.len, their_sig.data, their_sig.len)) {
        refuse(out, 6, "pair-setup", "the phone's signature is wrong");
        goto done;
    }
    if (name.len <= CP_PHONE_ID_MAX) memcpy(phone, name.data, name.len);
    if (!cp_phone_save(dir, phone, pub.data))
        fprintf(stderr, "[cp] pair-setup: couldn't save the phone's key, it will have to pair again\n");

    cp_hkdf_sha512(sign, s->session_key, 64, "Pair-Setup-Accessory-Sign-Salt", "Pair-Setup-Accessory-Sign-Info");
    join(&text, (cp_part[]){{sign, 32}, {id->id, strlen(id->id)}, {id->pub, 32}, {0}});
    cp_ed25519_sign(sig, id->secret, text.data, text.len);
    cp_buf_clear(&inner);
    cp_tlv8_put(&inner, CP_TLV_IDENTIFIER, id->id, strlen(id->id));
    cp_tlv8_put(&inner, CP_TLV_PUBLIC_KEY, id->pub, 32);
    cp_tlv8_put(&inner, CP_TLV_SIGNATURE, sig, 64);
    cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
    put_inner(out, key, "PS-Msg06", &inner);
    s->complete = true;
    fprintf(stderr, "[cp] pair-setup: paired\n");
done:
    cp_wipe(key, sizeof(key));
    cp_wipe(sign, sizeof(sign));
    cp_buf_free(&sealed);
    cp_buf_free(&inner);
    cp_buf_free(&name);
    cp_buf_free(&pub);
    cp_buf_free(&their_sig);
    cp_buf_free(&text);
}

void cp_pair_setup_handle(cp_pair_setup *s, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                          cp_buf *out) {
    uint8_t state = state_of(body, len);
    if (state == 1)
        setup_first(s, out);
    else if (state == 3)
        setup_second(s, body, len, out);
    else if (state == 5)
        setup_third(s, id, dir, body, len, out);
    else
        refuse(out, state, "pair-setup", "unexpected step");
}

/* --- pair-verify --- */

static void verify_first(cp_pair_verify *v, const cp_identity *id, const uint8_t *body, size_t len,
                         const uint8_t secret[32], cp_buf *out) {
    const uint8_t state = 2;
    uint8_t shared[32], sig[64];
    cp_buf phone = {0}, text = {0}, inner = {0};
    if (!cp_tlv8_get(&phone, body, len, CP_TLV_PUBLIC_KEY)) {
        refuse(out, 2, "pair-verify", "the first step has no key");
    } else if (phone.len != 32 || !cp_x25519_shared(shared, secret, phone.data)) {
        refuse(out, 1, "pair-verify", "the phone's key isn't usable");
    } else {
        memcpy(v->shared, shared, 32);
        memcpy(v->phone_pub, phone.data, 32);
        cp_x25519_public(v->our_pub, secret);
        cp_hkdf_sha512(v->seal_key, shared, 32, "Pair-Verify-Encrypt-Salt", "Pair-Verify-Encrypt-Info");
        v->started = true;

        join(&text, (cp_part[]){{v->our_pub, 32}, {id->id, strlen(id->id)}, {v->phone_pub, 32}, {0}});
        cp_ed25519_sign(sig, id->secret, text.data, text.len);
        cp_tlv8_put(&inner, CP_TLV_IDENTIFIER, id->id, strlen(id->id));
        cp_tlv8_put(&inner, CP_TLV_SIGNATURE, sig, 64);
        cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
        cp_tlv8_put(out, CP_TLV_PUBLIC_KEY, v->our_pub, 32);
        put_inner(out, v->seal_key, "PV-Msg02", &inner);
    }
    cp_wipe(shared, sizeof(shared));
    cp_buf_free(&phone);
    cp_buf_free(&text);
    cp_buf_free(&inner);
}

static void verify_second(cp_pair_verify *v, const char *dir, const uint8_t *body, size_t len, cp_buf *out) {
    const uint8_t state = 4;
    uint8_t key[32];
    char phone[CP_PHONE_ID_MAX + 1] = "";
    cp_buf sealed = {0}, inner = {0}, name = {0}, sig = {0}, text = {0};
    if (!v->started || !cp_tlv8_get(&sealed, body, len, CP_TLV_ENCRYPTED_DATA)) {
        refuse(out, 4, "pair-verify", "the second step came first, or without data");
    } else if (!open_inner(&inner, v->seal_key, "PV-Msg03", &sealed)) {
        refuse(out, 3, "pair-verify", "the second step can't be decrypted");
    } else if (!cp_tlv8_get(&name, inner.data, inner.len, CP_TLV_IDENTIFIER) ||
               !cp_tlv8_get(&sig, inner.data, inner.len, CP_TLV_SIGNATURE)) {
        refuse(out, 4, "pair-verify", "the second step lacks a name or signature");
    } else {
        if (name.len <= CP_PHONE_ID_MAX) memcpy(phone, name.data, name.len);
        join(&text, (cp_part[]){{v->phone_pub, 32}, {name.data, name.len}, {v->our_pub, 32}, {0}});
        if (!cp_phone_find(dir, phone, key)) {
            refuse(out, 4, "pair-verify", "this phone isn't paired");
        } else if (!cp_ed25519_verify(key, 32, text.data, text.len, sig.data, sig.len)) {
            refuse(out, 4, "pair-verify", "the phone's signature is wrong");
        } else {
            v->verified = true;
            memcpy(v->phone_id, phone, sizeof(phone));
            cp_tlv8_put(out, CP_TLV_STATE, &state, 1);
            fprintf(stderr, "[cp] pair-verify: verified\n");
        }
    }
    cp_buf_free(&sealed);
    cp_buf_free(&inner);
    cp_buf_free(&name);
    cp_buf_free(&sig);
    cp_buf_free(&text);
}

void cp_pair_verify_with(cp_pair_verify *v, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                         const uint8_t secret[32], cp_buf *out) {
    uint8_t state = state_of(body, len);
    if (state == 1)
        verify_first(v, id, body, len, secret, out);
    else if (state == 3)
        verify_second(v, dir, body, len, out);
    else
        refuse(out, state, "pair-verify", "unexpected step");
}

void cp_pair_verify_handle(cp_pair_verify *v, const cp_identity *id, const char *dir, const uint8_t *body, size_t len,
                           cp_buf *out) {
    uint8_t secret[32];
    cp_random(secret, sizeof(secret));
    cp_pair_verify_with(v, id, dir, body, len, secret, out);
    cp_wipe(secret, sizeof(secret));
}

/* --- auth-setup --- */

cp_auth_result cp_auth_setup_with(const cp_auth_chip *chip, const uint8_t *body, size_t len,
                                  const uint8_t secret[32], cp_buf *out) {
    uint8_t ours[32], shared[32], key[20], iv[20], digest[32];
    if (len != 33 || body[0] != 1) return CP_AUTH_BAD_REQUEST;
    const uint8_t *peer = body + 1;
    if (!cp_x25519_shared(shared, secret, peer)) return CP_AUTH_BAD_REQUEST;
    cp_x25519_public(ours, secret);
    cp_sha1(key, (cp_part[]){{"AES-KEY", 7}, {shared, 32}, {0}});
    cp_sha1(iv, (cp_part[]){{"AES-IV", 6}, {shared, 32}, {0}});
    cp_wipe(shared, sizeof(shared));

    /* A 2.0 chip, like the one in this box, signs a SHA-1 digest. Newer ones sign SHA-256. */
    cp_part text[] = {{ours, 32}, {peer, 32}, {0}};
    size_t digest_len;
    int major = chip->protocol_major(chip->ctx);
    if (major == 2) {
        cp_sha1(digest, text);
        digest_len = 20;
    } else {
        cp_sha256(digest, text);
        digest_len = 32;
    }
    cp_buf cert = {0}, sig = {0};
    bool ok = major >= 0 && chip->certificate(chip->ctx, &cert) && chip->sign(chip->ctx, digest, digest_len, &sig);
    if (ok) {
        cp_aes_ctr(sig.data, key, iv, sig.data, sig.len);
        cp_buf_put(out, ours, 32);
        cp_buf_be(out, cert.len, 4);
        cp_buf_put(out, cert.data, cert.len);
        cp_buf_be(out, sig.len, 4);
        cp_buf_put(out, sig.data, sig.len);
    }
    cp_buf_free(&cert);
    cp_buf_free(&sig);
    return ok ? CP_AUTH_OK : CP_AUTH_CHIP_FAILED;
}

cp_auth_result cp_auth_setup(const cp_auth_chip *chip, const uint8_t *body, size_t len, cp_buf *out) {
    uint8_t secret[32];
    cp_random(secret, sizeof(secret));
    cp_auth_result r = cp_auth_setup_with(chip, body, len, secret, out);
    cp_wipe(secret, sizeof(secret));
    return r;
}

/* --- Session keys and the encrypted connections --- */

/* Apple named these from the phone's side: it writes what we read. */
void cp_keys_control(const uint8_t shared[32], uint8_t read[32], uint8_t write[32]) {
    cp_hkdf_sha512(read, shared, 32, "Control-Salt", "Control-Write-Encryption-Key");
    cp_hkdf_sha512(write, shared, 32, "Control-Salt", "Control-Read-Encryption-Key");
}

/* Here we make the connection's requests, so the names fit our side. */
void cp_keys_events(const uint8_t shared[32], uint8_t read[32], uint8_t write[32]) {
    cp_hkdf_sha512(read, shared, 32, "Events-Salt", "Events-Read-Encryption-Key");
    cp_hkdf_sha512(write, shared, 32, "Events-Salt", "Events-Write-Encryption-Key");
}

void cp_key_stream(const uint8_t shared[32], uint64_t connection_id, bool to_box, uint8_t key[32]) {
    char salt[48];
    snprintf(salt, sizeof(salt), "DataStream-Salt%llu", (unsigned long long)connection_id);
    cp_hkdf_sha512(key, shared, 32, salt,
                   to_box ? "DataStream-Output-Encryption-Key" : "DataStream-Input-Encryption-Key");
}

void cp_cipher_init(cp_cipher *c, const uint8_t read[32], const uint8_t write[32]) {
    memset(c, 0, sizeof(*c));
    memcpy(c->read_key, read, 32);
    memcpy(c->write_key, write, 32);
}

bool cp_cipher_open(cp_cipher *c, cp_buf *sealed, cp_buf *plain) {
    size_t off = 0;
    bool ok = true;
    while (sealed->len - off >= 2) {
        const uint8_t *head = sealed->data + off;
        size_t n = (size_t)(head[0] | head[1] << 8);
        if (sealed->len - off < 2 + n + CP_TAG_LEN) break;
        uint8_t nonce[12];
        cp_nonce_counter(nonce, c->read_count);
        uint8_t *at = cp_buf_grow(plain, n);
        if (!cp_chacha_open(at, c->read_key, nonce, head + 2, n + CP_TAG_LEN, head, 2)) {
            plain->len -= n;
            ok = false;
            break;
        }
        c->read_count++;
        off += 2 + n + CP_TAG_LEN;
    }
    cp_buf_drop(sealed, off);
    return ok;
}

void cp_cipher_seal(cp_cipher *c, const uint8_t *plain, size_t len, cp_buf *out) {
    size_t off = 0;
    do {
        size_t n = len - off < RECORD_MAX ? len - off : RECORD_MAX;
        uint8_t nonce[12];
        cp_nonce_counter(nonce, c->write_count++);
        uint8_t *at = cp_buf_grow(out, 2 + n + CP_TAG_LEN);
        at[0] = (uint8_t)n;
        at[1] = (uint8_t)(n >> 8);
        cp_chacha_seal(at + 2, c->write_key, nonce, plain + off, n, at, 2);
        off += n;
    } while (off < len);
}
