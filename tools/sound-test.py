#!/usr/bin/env python3
"""Tests image/rootfs/etc/asound.conf and the equalizer on a Linux PC with a sound card.

    tools/sound-test.py [LIBASOUND]

LIBASOUND: a PC build of the alsa-lib version in the image (1.1.7), as versions differ.
The sound is too quiet to hear. Volume controls made on the PC's card are removed again.
"""
import ctypes as C, os, struct, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = sys.argv[1] if len(sys.argv) > 1 else "libasound.so.2"
OUTPUTS = ["softvol", "softvol1", "softvol2", "softvol3", "softvol4", "softvol5"]


def child(conf, name, rate, channels, seconds):
    os.environ["ALSA_CONFIG_PATH"] = "/usr/share/alsa/alsa.conf:" + conf
    a = C.CDLL(LIB)
    a.snd_strerror.restype = C.c_char_p
    a.snd_pcm_writei.restype = C.c_long
    h = C.c_void_p()
    for what, r in (
        ("open", lambda: a.snd_pcm_open(C.byref(h), name.encode(), 0, 0)),
        # as aap_audio.c does: 16 bit, interleaved, 200 ms
        ("set up", lambda: a.snd_pcm_set_params(h, 2, 3, channels, rate, 1, 200000)),
    ):
        r = r()
        if r:
            sys.exit("can't %s: %s" % (what, a.snd_strerror(r).decode()))
    n = int(rate * seconds)
    data = struct.pack("<" + "h" * channels, *(20, -40)[:channels]) * n
    if a.snd_pcm_writei(h, data, C.c_ulong(n)) != n:
        sys.exit("not everything was played")
    a.snd_pcm_drain(h)
    a.snd_pcm_close(h)


def remove_controls():
    a = C.CDLL(LIB)
    h = C.c_void_p()
    if a.snd_ctl_open(C.byref(h), b"hw:0", 0):
        return
    for n in [""] + list("12345"):
        i = C.c_void_p()
        a.snd_ctl_elem_id_malloc(C.byref(i))
        a.snd_ctl_elem_id_set_interface(i, 2)
        a.snd_ctl_elem_id_set_name(i, ("softmaster" + n).encode())
        a.snd_ctl_elem_remove(h, i)
    a.snd_ctl_close(h)


def main():
    failed = 0
    with tempfile.TemporaryDirectory() as d:
        eq = os.path.join(HERE, "custom_ui/ladspa_eq")
        subprocess.check_call(["gcc", "-shared", "-fPIC", "-O2", "-I" + eq, "-o", d + "/carpi_eq.so",
                               eq + "/carpi_eq.c", "-lm"])
        subprocess.check_call(["gcc", "-O2", "-I" + eq, "-DCARPI_EQ_PARAMS_PRIMARY_PATH=\"%s/params\"" % d,
                               "-o", d + "/eqtest", eq + "/test.c", "-lm"])
        failed += subprocess.call([d + "/eqtest"])
        text = open(HERE + "/image/rootfs/etc/asound.conf").read().replace("/usr/lib/ladspa", d)
        conf, taps = d + "/asound.conf", d + "/tap.conf"
        open(conf, "w").write(text)
        # the same, also writing what volume2 gets to a file
        open(taps, "w").write(text.replace('"plug:volume2"', '"plug:tap"') +
                              '\npcm.tap { type file slave.pcm "volume2" file "%s/out" format raw }\n' % d)

        def start(c, name, rate, channels, seconds=0.2):
            return subprocess.Popen([sys.executable, __file__, LIB, "--child", c, name, str(rate),
                                     str(channels), str(seconds)], stderr=subprocess.PIPE, text=True)

        def finish(p, label):
            nonlocal failed
            try:
                err = p.communicate(timeout=10)[1].strip()
            except subprocess.TimeoutExpired:
                p.kill()
                err = "hangs"
            ok = p.returncode == 0
            failed += not ok
            print("%-4s  %s%s" % ("ok" if ok else "FAIL", label, "" if ok else ": " + (err.splitlines() or ["?"])[-1]))

        for name in OUTPUTS:
            for rate, ch in ((48000, 2), (44100, 2), (16000, 1)):
                finish(start(conf, "plug:" + name, rate, ch), "plug:%s %d Hz, %d ch" % (name, rate, ch))
        # what "default" means on the box; on a PC, PipeWire often takes that name
        finish(start(conf, "plug:asymed", 44100, 2), "default (plug:asymed) 44100 Hz, 2 ch")

        three = [("plug:softvol2", 48000, 2), ("plug:softvol1", 16000, 1), ("plug:softvol4", 16000, 1)]
        for p, x in [(start(conf, *x, 1), x) for x in three]:
            finish(p, "at the same time: %s %d Hz" % x[:2])

        finish(start(taps, "plug:softvol2", 48000, 2), "music, recorded behind the equalizer")
        raw = open(d + "/out", "rb").read()
        s = struct.unpack("<%dh" % (len(raw) // 2), raw)
        good = len(s) >= 2 * 9600 and all(abs(l - 20) <= 1 and abs(r + 40) <= 1 for l, r in zip(s[200:19000:2], s[201:19000:2]))
        failed += not good
        print("%-4s  left stays left, right stays right, same level %s" % ("ok" if good else "FAIL", s[1000:1004]))
    remove_controls()
    print("%d failed" % failed if failed else "All sound tests passed")
    return failed > 0


if __name__ == "__main__":
    if "--child" in sys.argv:
        i = sys.argv.index("--child")
        c, name, rate, ch, sec = sys.argv[i + 1:]
        child(c, name, int(rate), int(ch), float(sec))
    else:
        sys.exit(main())
