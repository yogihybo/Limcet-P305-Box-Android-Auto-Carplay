// SPDX-License-Identifier: GPL-3.0-or-later
// Based on LIVI by Lasse Heitgres (https://github.com/f-io/LIVI). See NOTICE.
//
// Reads one question per line and answers each with one line. ../ask.c does the same with our code.

use std::io::{BufRead, Write};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

use iap2_link::{Event, LinkConfig, LinkEngine, LinkState};
use livi_cp::reference::Reference;
use livi_helper_stack::bringup::{CpConfig, run_accessory};
use livi_helper_stack::ident::{Identity, Transport};
use livi_helper_stack::vehicle::{Fuels, Plugs, VehicleFeed};
use livi_helper_stack::{AsyncAuth, AuthError, ChannelError, ControlChannel};
use tokio::sync::mpsc;

/// Copied there by setup_reference.sh: LIVI's receivers of sound and video, without the players around them.
mod screen;
#[allow(dead_code)]
mod sound;

fn hex(b: &[u8]) -> String {
    b.iter().map(|x| format!("{x:02x}")).collect()
}

fn unhex(s: &str) -> Vec<u8> {
    (0..s.len()).step_by(2).map(|i| u8::from_str_radix(&s[i..i + 2], 16).unwrap()).collect()
}

/// A list of steps: s@time, f@time:hex, t@time, x@time:session:hex, e@time
fn link(steps: &[&str]) -> String {
    let mut l = LinkEngine::new(LinkConfig::default());
    let mut out = String::new();
    for step in steps {
        let mut parts = step.split(':');
        let (what, now) = parts.next().unwrap().split_once('@').unwrap();
        let now: u64 = now.parse().unwrap();
        match what {
            "s" => l.start(false, now),
            "f" => l.feed(&unhex(parts.next().unwrap()), now),
            "t" => l.advance_time(now),
            "x" => {
                let session = parts.next().unwrap().parse().unwrap();
                l.send(session, unhex(parts.next().unwrap()), now);
            }
            _ => l.feed_eof(),
        }
        let state = match l.state() {
            LinkState::Idle => 0,
            LinkState::DetectIap2Support => 1,
            LinkState::Negotiate => 2,
            LinkState::Normal => 3,
            LinkState::Dead => 4,
        };
        out += &format!("{state} {} {}", l.next_deadline().unwrap_or(0), hex(&l.take_output()));
        while let Some(e) = l.poll_event() {
            match e {
                Event::Control(d) => out += &format!(" 10:{}", hex(&d)),
                Event::FileTransfer(d) => out += &format!(" 12:{}", hex(&d)),
                _ => {}
            }
        }
        out += " | ";
    }
    out
}

struct Pipe(mpsc::UnboundedReceiver<Vec<u8>>, mpsc::UnboundedSender<Vec<u8>>);

impl ControlChannel for Pipe {
    async fn send(&mut self, frame: Vec<u8>) -> Result<(), ChannelError> {
        self.1.send(frame).map_err(|_| ChannelError::Closed)
    }
    async fn recv(&mut self) -> Option<Vec<u8>> {
        self.0.recv().await
    }
}

struct Chip;

impl AsyncAuth for Chip {
    async fn read_certificate(&mut self) -> Result<Vec<u8>, AuthError> {
        Ok((0..908).map(|i| (i % 251) as u8).collect())
    }
    async fn sign(&mut self, challenge: Vec<u8>) -> Result<Vec<u8>, AuthError> {
        Ok(challenge.iter().rev().copied().collect())
    }
    async fn protocol_major(&mut self) -> Result<u8, AuthError> {
        Ok(2)
    }
}

/// The messages of the phone, all at once: what matters is what is answered.
fn session(messages: &[&str]) -> String {
    let rt = tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap();
    rt.block_on(async {
        let (to_us, from_phone) = mpsc::unbounded_channel();
        let (from_us, mut to_phone) = mpsc::unbounded_channel();
        for m in messages {
            to_us.send(unhex(m)).unwrap();
        }
        drop(to_us);
        let (events, mut heard) = mpsc::channel(1000);
        let id = Identity {
            name: "Limcet Auto".into(),
            ssid: "Limcet Auto".into(),
            bt_mac: [0xaa, 0xbb, 0xcc, 0x11, 0x22, 0x33],
            fuels: Fuels::parse("Gasoline"),
            plugs: Plugs::default(),
            theme: None,
        };
        let cp = CpConfig {
            wifi_iface: String::new(),
            ssid: "Limcet Auto".into(),
            passphrase: "a passphrase".into(),
            channel: livi_wifi::Channel::of_number(36),
            airplay_port: 7000,
            source_version: "950.7.1".into(),
            public_key: "00ff".repeat(16),
            transport: Transport::Wireless,
            av_iface: None,
            av_address: Some("fe80::1234:5678".into()),
            av_iface_late: None,
            available_current_ma: 0,
            device_id: Some("AA:BB:CC:DD:EE:FF".into()),
            ap_mac: None,
            ap_on_air: None,
            on_cable: None,
            start_again: None,
            theme: None,
        };
        run_accessory(Pipe(from_phone, from_us), Chip, id, cp, events, VehicleFeed::quiet()).await;
        let mut out = String::new();
        while let Ok(frame) = to_phone.try_recv() {
            out += &hex(&frame);
        }
        let mut failed = false;
        while let Ok(e) = heard.try_recv() {
            // running out of messages is how every test ends
            failed |= matches!(e, livi_helper_stack::bringup::BringupEvent::Failed(why) if !why.contains("closed"));
        }
        format!("{} {out}", if failed { "failed" } else { "ok" })
    })
}

/// port, device, version, pairing id, public key, address, packet
fn mdns(a: &[&str]) -> String {
    let txt = livi_helper_stack::bonjour::txt_records(a[1], a[2], a[4], a[3]);
    let port = a[0].parse().unwrap();
    let s = livi_mdns::service::Service::new("LIVI", "_airplay._tcp", "LIVI", port, &txt, a[5].parse().unwrap());
    let asked = s.asked(&unhex(a[6].trim_start_matches('.')));
    format!("{} {}", asked.map_or("no".into(), |u| format!("asked {}", u as u8)), hex(&s.records()))
}

#[derive(Clone, Default)]
struct Seen(Arc<Mutex<String>>);

impl Seen {
    fn add(&self, s: String) {
        self.0.lock().unwrap().push_str(&s);
    }
}

/// The parts of a picture have their length in front, decoders want start codes.
fn start_codes(mut p: &[u8]) -> String {
    let mut out = String::new();
    while p.len() >= 4 {
        let n = u32::from_be_bytes([p[0], p[1], p[2], p[3]]) as usize;
        out += &format!("00000001{}", hex(&p[4..4 + n]));
        p = &p[4 + n..];
    }
    out
}

impl screen::ScreenSink for Seen {
    fn on_config(&mut self, _codec: livi_video::nal::CpCodec, atom: &[u8]) {
        let (mut at, mut out) = (5, String::from("v:"));
        for mask in [0x1f, 0xff] {
            let count = atom[at] & mask;
            at += 1;
            for _ in 0..count {
                let n = usize::from(atom[at]) << 8 | usize::from(atom[at + 1]);
                out += &format!("00000001{}", hex(&atom[at + 2..at + 2 + n]));
                at += 2 + n;
            }
        }
        self.add(out + " ");
    }
    fn on_frame(&mut self, nal: &[u8]) {
        if nal.len() >= 16 {
            self.add(format!("v:{} ", start_codes(nal)));
        }
    }
}

impl sound::AudioSink for Seen {
    fn on_started(&mut self, _first_sample: u32) {}
    fn on_rtp(&mut self, rtp: &[u8], sample: u32) {
        self.add(format!("p:{sample}:{} ", hex(&rtp[12..])));
    }
}

/// key, then the bytes in pieces
fn video(a: &[&str]) -> String {
    let seen = Seen::default();
    let mut s = screen::ScreenStream::new(unhex(a[0]).try_into().unwrap(), Box::new(seen.clone()));
    for piece in &a[1..] {
        if s.push(&unhex(piece)).is_err() {
            seen.add("stop ".into());
            break;
        }
    }
    seen.0.lock().unwrap().clone()
}

/// key, then steps: p:packet, r:packet that was asked for, a:time to ask for lost ones
fn rtp(a: &[&str]) -> String {
    let (seen, start) = (Seen::default(), Instant::now());
    let mut s = sound::AudioStream::new(unhex(a[0]).try_into().unwrap(), Box::new(seen.clone()));
    for step in &a[1..] {
        match step.split_at(2) {
            ("p:", data) => s.push(&unhex(data)),
            ("r:", data) => s.push_resent(&unhex(data)),
            (_, ms) => {
                for (first, count) in s.resend_requests(start + Duration::from_millis(ms.parse().unwrap())) {
                    seen.add(format!("a:{first}+{count} "));
                }
            }
        }
    }
    seen.0.lock().unwrap().clone()
}

fn main() {
    let dir = std::env::args().nth(1).expect("a folder for the pairings");
    if std::env::args().nth(2).is_some_and(|a| a == "--serve") {
        let rt = tokio::runtime::Builder::new_current_thread().enable_all().build().unwrap();
        rt.block_on(livi_cp::reference::serve(dir.into()));
        std::process::exit(0);
    }
    let mut reference = Reference::new(dir.into());
    let stdin = std::io::stdin();
    for line in stdin.lock().lines() {
        let line = line.unwrap();
        let args: Vec<&str> = line.split(' ').collect();
        let answer = match args[0] {
            "link" => link(&args[1..]),
            "mdns" => mdns(&args[1..]),
            "session" => session(&args[1..]),
            "video" => video(&args[1..]),
            "rtp" => rtp(&args[1..]),
            _ => reference.run(&args).expect("unknown question"),
        };
        // LIVI prints its log to the same place
        println!("= {}", answer.trim_end());
        std::io::stdout().flush().unwrap();
    }
}
