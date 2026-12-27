// SPDX-License-Identifier: GPL-3.0-or-later
// Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE.
//
// Goes into livi-cp as src/reference.rs: most of that crate can only be used from inside it.

use std::collections::HashMap;
use std::path::PathBuf;

use crate::bplist::{decode, encode};
use crate::control_cipher::ControlCipher;
use crate::hid::{Contact, KnobState, knob_report, touch_report};
use crate::identity::{Identity, derived_accessory_id, hex, unhex};
use crate::info::{DisplayConfig, Icon, InfoConfig, Insets, build};
use crate::pair_setup::PairSetup;
use crate::pair_verify::PairVerify;
use crate::pairings::Pairings;
use crate::rtsp::{Response, build_response, parse};
use crate::srp::SrpServer;
use crate::{session_keys, tlv8};
use livi_crypto::*;

fn b(s: &str) -> Vec<u8> {
    unhex(s.trim_start_matches('.')).expect("hex")
}

fn k<const N: usize>(s: &str) -> [u8; N] {
    b(s).try_into().expect("length")
}

fn n(s: &str) -> i64 {
    s.parse().expect("number")
}

fn insets(s: &str) -> Option<Insets> {
    let v: Vec<i64> = s.split(',').filter(|p| *p != "-").map(n).collect();
    (v.len() == 4).then(|| Insets { top: v[0], bottom: v[1], left: v[2], right: v[3] })
}

pub struct Reference {
    setup: PairSetup,
    verify: PairVerify,
    dir: PathBuf,
}

impl Reference {
    pub fn new(dir: PathBuf) -> Self {
        Self { setup: PairSetup::new(), verify: PairVerify::new(), dir }
    }

    fn identity(secret: &str) -> Identity {
        let secret = k::<32>(secret);
        Identity {
            secret,
            public: ed25519_public(&secret),
            pairing_id: "11111111-2222-4333-8444-555555555555".into(),
        }
    }

    pub fn run(&mut self, a: &[&str]) -> Option<String> {
        let pairings = Pairings::new(self.dir.join("pairings.json"));
        Some(match a[0] {
            "tlv_enc" => {
                let items: Vec<(u8, Vec<u8>)> =
                    a[1..].iter().map(|i| i.split_once(':').unwrap()).map(|(t, v)| (n(t) as u8, b(v))).collect();
                let items: Vec<(u8, &[u8])> = items.iter().map(|(t, v)| (*t, v.as_slice())).collect();
                hex(&tlv8::encode(&items))
            }
            "tlv_dec" => tlv8::decode(&b(a[1])).iter().map(|(t, v)| format!("{t}:{} ", hex(v))).collect(),
            "plist" => decode(&b(a[1])).map_or("refused".into(), |v| hex(&encode(&v))),
            "hkdf" => hex(&hkdf_sha512(&b(a[1]), a[2].as_bytes(), a[3].as_bytes())),
            "sha" => format!("{} {} {}", hex(&sha1(&[&b(a[1])])), hex(&sha256(&[&b(a[1])])), hex(&sha512(&[&b(a[1])]))),
            "seal" => hex(&chacha_seal(&k(a[1]), &k(a[2]), &b(a[3]), &b(a[4]))),
            "open" => chacha_open(&k(a[1]), &k(a[2]), &b(a[3]), &b(a[4])).map_or("refused".into(), |v| hex(&v)),
            "ctr" => hex(&aes_ctr128(&k(a[1]), &k(a[2]), &b(a[3]))),
            "sign" => format!("{} {}", hex(&ed25519_public(&k(a[1]))), hex(&ed25519_sign(&k(a[1]), &b(a[2])))),
            "check" => ed25519_verify(&b(a[1]), &b(a[2]), &b(a[3])).to_string(),
            "nonce" => format!("{} {}", hex(&nonce64(a[1].parse().unwrap())), hex(&nonce_label(a[2]))),
            "keys" => {
                let s = b(a[1]);
                let (c, e) = (session_keys::control(&s), session_keys::events(&s));
                let out = session_keys::data_stream(&s, a[2], session_keys::DATA_OUT);
                let mic = session_keys::data_stream(&s, a[2], session_keys::DATA_IN);
                [c.0, c.1, e.0, e.1, out, mic].iter().map(|x| hex(x) + " ").collect()
            }
            "srp" => {
                let s = SrpServer::with_secrets("Pair-Setup", "3939", k(a[1]), k(a[2]));
                let r = s.verify(&b(a[3]), &b(a[4]));
                let r = r.map_or("refused".into(), |v| format!("{} {}", hex(&v.session_key), hex(&v.server_proof)));
                format!("{} {r}", hex(&s.public))
            }
            "seals" => {
                let mut c = ControlCipher::new(k(a[1]), k(a[2]));
                a[3..].iter().map(|m| hex(&c.encrypt(&b(m))) + " ").collect()
            }
            "opens" => {
                let mut c = ControlCipher::new(k(a[1]), k(a[2]));
                let (mut sealed, mut plain, mut out) = (Vec::new(), Vec::new(), String::new());
                for piece in &a[3..] {
                    sealed.extend(b(piece));
                    let ok = c.open(&mut sealed, &mut plain).is_ok();
                    out += &format!("{} {} ", if ok { "ok" } else { "refused" }, hex(&plain));
                    if !ok {
                        break;
                    }
                }
                out
            }
            "rtsp" => match parse(&b(a[1])) {
                Err(_) => "refused".into(),
                Ok((requests, rest)) => {
                    let mut out = String::new();
                    for r in &requests {
                        let h = |name: &str| r.headers.get(name).map_or("-".into(), |v| hex(v.as_bytes()));
                        out += &format!(
                            "{} {} {} {} {} {} ",
                            hex(r.method.as_bytes()), hex(r.path.as_bytes()), hex(r.protocol.as_bytes()),
                            h("cseq"), h("x-test"), hex(&r.body)
                        );
                        let answer = Response {
                            status: Some(n(a[2]) as u16),
                            headers: vec![("Content-Type".into(), "text/x".into())],
                            body: b(a[3]),
                            ..Default::default()
                        };
                        out += &format!("{} ", hex(&build_response(r, answer)));
                    }
                    out + &hex(&rest)
                }
            },
            "touch" => {
                let c = |i: usize| Contact { x: n(a[i]) as f64, y: n(a[i + 1]) as f64, down: a[i + 2] == "1" };
                let all: Vec<Contact> = (1..a.len()).step_by(3).map(c).collect();
                hex(&touch_report(&all))
            }
            "knob" => hex(&knob_report(KnobState {
                select: a[1] == "1",
                home: a[2] == "1",
                back: a[3] == "1",
                x: n(a[4]) as f64,
                y: n(a[5]) as f64,
                wheel: n(a[6]) as f64,
            })),
            "mac" => derived_accessory_id(a[1]),
            "info" => {
                let f: HashMap<&str, &str> = a[1..].iter().filter_map(|p| p.split_once('=')).collect();
                let num = |key: &str| n(f[key]);
                let mm = |key: &str| Some(num(key)).filter(|v| *v != 0);
                let icon = b(f["icon"]);
                let safe = insets(f["safe"]);
                hex(&encode(&build(&InfoConfig {
                    device_name: f["name"].into(),
                    device_id: "AA:BB:CC:DD:EE:FF".into(),
                    bt_mac: "11:22:33:44:55:66".into(),
                    source_version: "950.7.1".into(),
                    hevc: false,
                    video_playback: false,
                    main: DisplayConfig {
                        width_pixels: num("w"),
                        height_pixels: num("h"),
                        width_physical_mm: mm("wmm"),
                        height_physical_mm: mm("hmm"),
                        fps: Some(num("fps")),
                        primary_input_device: Some(num("input")),
                        view_area: insets(f["view"]),
                        safe_area: safe,
                        safe_area_draw_outside: Some(f["outside"] == "1"),
                        ui_night: f["night"] == "1",
                        map_night: f["night"] == "1",
                        ..Default::default()
                    },
                    cluster: None,
                    entertainment_sample_rate: num("rate") as u32,
                    disable_audio_output: false,
                    oem_label: "Car".into(),
                    icons: if icon.is_empty() {
                        vec![]
                    } else {
                        vec![Icon { width_pixels: 120, height_pixels: 120, png: icon }]
                    },
                    right_hand_drive: f["rhd"] == "1",
                    theme_displays: None,
                    appearance_setting: num("setting") as u64,
                })))
            }
            "pair_reset" => {
                self.setup = PairSetup::new();
                self.verify = PairVerify::new();
                String::new()
            }
            "pair_setup" => hex(&self.setup.handle(&b(a[2]), &Self::identity(a[1]), &pairings)),
            "pair_verify" => hex(&self.verify.handle(&b(a[2]), &Self::identity(a[1]), &pairings)),
            _ => return None,
        })
    }
}
