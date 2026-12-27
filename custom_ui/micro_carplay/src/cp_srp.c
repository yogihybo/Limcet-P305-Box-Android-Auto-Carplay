/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE. */
#include "cp_srp.h"

#include <openssl/bn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t G[1] = {5};

static void must(int ok) {
    if (!ok) {
        fputs("[cp] OpenSSL failed: srp\n", stderr);
        abort();
    }
}

/* Without leading zeros, but at least one byte. */
static size_t short_form(const BIGNUM *n, uint8_t out[CP_SRP_LEN]) {
    if (BN_is_zero(n)) {
        out[0] = 0;
        return 1;
    }
    return (size_t)BN_bn2bin(n, out);
}

static BIGNUM *from_hash(const uint8_t h[64]) {
    BIGNUM *n = BN_bin2bn(h, 64, NULL);
    must(n != NULL);
    return n;
}

static BIGNUM *verifier(const cp_srp *s, const BIGNUM *n, const BIGNUM *g, BN_CTX *ctx) {
    uint8_t inner[64], h[64];
    cp_sha512(inner, (cp_part[]){{s->user, strlen(s->user)}, {":", 1}, {s->password, strlen(s->password)}, {0}});
    cp_sha512(h, (cp_part[]){{s->salt, 16}, {inner, 64}, {0}});
    BIGNUM *x = from_hash(h), *v = BN_new();
    must(v && BN_mod_exp(v, g, x, n, ctx));
    BN_clear_free(x);
    return v;
}

void cp_srp_start_with(cp_srp *s, const char *user, const char *password, const uint8_t salt[16],
                       const uint8_t secret[32]) {
    memset(s, 0, sizeof(*s));
    snprintf(s->user, sizeof(s->user), "%s", user);
    snprintf(s->password, sizeof(s->password), "%s", password);
    memcpy(s->salt, salt, 16);
    memcpy(s->secret, secret, 32);

    BN_CTX *ctx = BN_CTX_new();
    BIGNUM *n = BN_get_rfc3526_prime_3072(NULL), *g = BN_bin2bn(G, 1, NULL), *b = BN_bin2bn(secret, 32, NULL);
    must(ctx && n && g && b);
    uint8_t n_bytes[CP_SRP_LEN], g_bytes[CP_SRP_LEN] = {0}, h[64];
    must(BN_bn2binpad(n, n_bytes, CP_SRP_LEN) == CP_SRP_LEN);
    g_bytes[CP_SRP_LEN - 1] = G[0];
    cp_sha512(h, (cp_part[]){{n_bytes, CP_SRP_LEN}, {g_bytes, CP_SRP_LEN}, {0}});

    /* B = k*v + g^b */
    BIGNUM *k = from_hash(h), *v = verifier(s, n, g, ctx), *pub = BN_new(), *kv = BN_new();
    BN_set_flags(b, BN_FLG_CONSTTIME);
    must(pub && kv && BN_mod_mul(kv, k, v, n, ctx) && BN_mod_exp(pub, g, b, n, ctx) &&
         BN_mod_add(pub, pub, kv, n, ctx) && BN_bn2binpad(pub, s->pub, CP_SRP_LEN) == CP_SRP_LEN);
    BN_free(k);
    BN_free(v);
    BN_free(pub);
    BN_free(kv);
    BN_free(n);
    BN_free(g);
    BN_clear_free(b);
    BN_CTX_free(ctx);
}

void cp_srp_start(cp_srp *s, const char *user, const char *password) {
    uint8_t salt[16], secret[32];
    cp_random(salt, sizeof(salt));
    cp_random(secret, sizeof(secret));
    cp_srp_start_with(s, user, password, salt, secret);
    cp_wipe(secret, sizeof(secret));
}

bool cp_srp_verify(const cp_srp *s, const uint8_t *phone_pub, size_t phone_pub_len, const uint8_t *proof,
                   size_t proof_len, uint8_t session_key[64], uint8_t our_proof[64]) {
    if (proof_len != 64 || phone_pub_len > CP_SRP_LEN) return false;
    bool ok = false;
    BN_CTX *ctx = BN_CTX_new();
    BIGNUM *n = BN_get_rfc3526_prime_3072(NULL), *g = BN_bin2bn(G, 1, NULL), *rest = BN_new();
    BIGNUM *a = BN_bin2bn(phone_pub, (int)phone_pub_len, NULL), *b = BN_bin2bn(s->secret, 32, NULL);
    must(ctx && n && g && a && b && rest && BN_mod(rest, a, n, ctx));
    if (!BN_is_zero(rest)) {
        uint8_t a_bytes[CP_SRP_LEN], n_bytes[CP_SRP_LEN], shared[CP_SRP_LEN], h[64];
        must(BN_bn2binpad(a, a_bytes, CP_SRP_LEN) == CP_SRP_LEN && BN_bn2binpad(n, n_bytes, CP_SRP_LEN) == CP_SRP_LEN);

        /* S = (A * v^u) ^ b */
        cp_sha512(h, (cp_part[]){{a_bytes, CP_SRP_LEN}, {s->pub, CP_SRP_LEN}, {0}});
        BIGNUM *u = from_hash(h), *v = verifier(s, n, g, ctx), *t = BN_new();
        BN_set_flags(b, BN_FLG_CONSTTIME);
        must(t && BN_mod_exp(t, v, u, n, ctx) && BN_mod_mul(t, t, a, n, ctx) && BN_mod_exp(t, t, b, n, ctx));
        size_t len = short_form(t, shared);
        cp_sha512(session_key, (cp_part[]){{shared, len}, {0}});
        BN_free(u);
        BN_free(v);
        BN_clear_free(t);
        cp_wipe(shared, sizeof(shared));

        uint8_t hn[64], hg[64], hu[64], expected[64];
        cp_sha512(hn, (cp_part[]){{n_bytes, CP_SRP_LEN}, {0}});
        cp_sha512(hg, (cp_part[]){{G, 1}, {0}});
        for (int i = 0; i < 64; i++) hn[i] ^= hg[i];
        cp_sha512(hu, (cp_part[]){{s->user, strlen(s->user)}, {0}});
        cp_sha512(expected, (cp_part[]){{hn, 64},
                                        {hu, 64},
                                        {s->salt, 16},
                                        {a_bytes, CP_SRP_LEN},
                                        {s->pub, CP_SRP_LEN},
                                        {session_key, 64},
                                        {0}});
        ok = cp_same(expected, proof, 64);
        if (ok) cp_sha512(our_proof, (cp_part[]){{a_bytes, CP_SRP_LEN}, {proof, 64}, {session_key, 64}, {0}});
    }
    if (!ok) cp_wipe(session_key, 64);
    BN_free(n);
    BN_free(g);
    BN_free(a);
    BN_free(rest);
    BN_clear_free(b);
    BN_CTX_free(ctx);
    return ok;
}
