#!/usr/bin/env python3
"""Sanity-check the reconstructed factory MCU images against their patch maps.

Two checks over every gap-filled (reconstructed) word, for both the
bootloader and the application (see docs/mcu/MCU_FIRMWARE_VERIFIED_FINDINGS.md
sections 32-33):

1. Annotation check: each patch-map entry's word is decoded in context
   (every instruction alignment overlapping it) and its mnemonics are
   compared with the entry's own description. A word whose bytes don't
   decode to what its annotation says is flagged -- this is how the
   byte-order errors (each halfword's bytes written in display order
   instead of little-endian) were found.
2. Call-target check: every BL that overlaps a reconstructed byte must
   target an address that silicon-read code also calls; otherwise it's
   tested with first/second/both halfwords byte-swapped and reported if a
   swap would produce a known target. A reconstructed BL whose target no
   silicon-read code calls must land on a plausible function entry (a push,
   or the instruction after a return/branch) -- this caught a BL into the
   middle of a function (section 34).
3. Entry check: the halfword before every function entry that silicon-read
   code calls must end the previous function (return, branch, nop pad) or be
   literal data, if it was reconstructed -- this caught a function whose
   epilogue and the next function's prologue were both missing (section 34).
4. Branch-target check: no silicon-read branch may land on the second
   halfword of a reconstructed 32-bit instruction (section 35).
5. Literal check: a reconstructed `ldr rX, [pc, #imm]` must load a literal
   that some silicon-read `ldr` also loads -- a wrong offset reads code or
   a neighbouring literal (section 35).
6. Straddle check: where a silicon-read halfword starts a 32-bit
   instruction whose second halfword was reconstructed, that instruction
   must decode sensibly (no PC as a load/store register, no sp offset past
   0x200). Catches patches written as a whole instruction one halfword too
   late, which leaves `F88D F88D` (`strb.w pc, [sp, #0x88d]`) -- four such
   words were found this way (section 51).
7. Pointer-table check: check 3's rule, for functions that silicon-read tables
   point at. Found a function that began one halfword early (section 56).

Exit status 0 = clean. Needs `capstone` (pip install capstone).

Usage: python3 tools/verify_mcu_reconstruction.py
"""
import importlib.util, os, re, struct, sys

try:
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB)
except ImportError:
    try:
        import ctypes, ctypes.util
        libname = ctypes.util.find_library("capstone") or "libcapstone.so.4"
        class CtypesCapstone:
            def __init__(self, libpath):
                self.lib = ctypes.CDLL(libpath)
                self.CS_ARCH_ARM = 0
                self.CS_MODE_THUMB = 16

                class cs_insn(ctypes.Structure):
                    _fields_ = [
                        ("id", ctypes.c_uint),
                        ("address", ctypes.c_uint64),
                        ("size", ctypes.c_uint16),
                        ("bytes", ctypes.c_uint8 * 16),
                        ("mnemonic", ctypes.c_char * 32),
                        ("op_str", ctypes.c_char * 160),
                        ("detail", ctypes.c_void_p),
                    ]
                self.cs_insn = cs_insn
                self.handle = ctypes.c_size_t()
                ret = self.lib.cs_open(self.CS_ARCH_ARM, self.CS_MODE_THUMB, ctypes.byref(self.handle))
                if ret != 0:
                    raise RuntimeError(f"cs_open failed: {ret}")

            def __del__(self):
                if hasattr(self, "handle") and self.handle.value:
                    self.lib.cs_close(ctypes.byref(self.handle))

            class InsnWrapper:
                def __init__(self, raw):
                    self.address = raw.address
                    self.size = raw.size
                    self.mnemonic = raw.mnemonic.decode("ascii", errors="ignore")
                    self.op_str = raw.op_str.decode("ascii", errors="ignore")

            def disasm(self, code_bytes, address, count=0):
                code = bytes(code_bytes)
                insns_ptr = ctypes.POINTER(self.cs_insn)()
                n = self.lib.cs_disasm(self.handle, code, len(code), address, count, ctypes.byref(insns_ptr))
                if n == 0 or not insns_ptr:
                    return []
                res = [self.InsnWrapper(insns_ptr[i]) for i in range(n)]
                self.lib.cs_free(insns_ptr, n)
                return res

        md = CtypesCapstone(libname)
    except Exception:
        import subprocess, tempfile

        class ObjdumpDisassembler:
            def __init__(self):
                self._cache = {}

            def _disasm_block(self, code_bytes, base_addr):
                key = (code_bytes, base_addr)
                if key in self._cache:
                    return self._cache[key]
                with tempfile.NamedTemporaryFile(delete=True) as f:
                    f.write(code_bytes)
                    f.flush()
                    cmd = ["arm-linux-gnueabihf-objdump", "-b", "binary", "-m", "arm", "-M", "force-thumb",
                           f"--adjust-vma={base_addr}", "-D", f.name]
                    res = subprocess.run(cmd, capture_output=True, text=True)
                out = []
                for line in res.stdout.splitlines():
                    line = line.strip()
                    if not line or ":" not in line:
                        continue
                    parts = line.split(":", 1)
                    try:
                        addr = int(parts[0], 16)
                    except ValueError:
                        continue
                    rest = parts[1].strip().split(None, 2)
                    if len(rest) >= 2:
                        raw_hex = rest[0].replace(" ", "")
                        class Insn: pass
                        insn = Insn()
                        insn.address = addr
                        insn.mnemonic = rest[1]
                        insn.op_str = rest[2] if len(rest) > 2 else ""
                        insn.size = len(raw_hex) // 2
                        out.append(insn)
                self._cache[key] = out
                return out

            def disasm(self, code_bytes, base_addr, count=0):
                insns = self._disasm_block(bytes(code_bytes), base_addr)
                if count > 0:
                    return insns[:count]
                return insns

        md = ObjdumpDisassembler()

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DUMPS = os.path.join(ROOT, "hardware/MCU/live_dumps/vehicle_live_2026-09-14")
TARGETS = (
    ("BOOT", "live_factory_bootloader_12k", "patch_factory_bootloader_live.py", "FACTORY_PATCH_MAP", 0x08000000),
    ("APP", "live_factory_app_52k", "patch_factory_app_live.py", "FACTORY_APP_PATCH_MAP", 0x08003000),
)
MNEM = set(("push pop bl blx b bx ldr ldrb ldrh ldrsb ldrsh str strb strh mov movs movw movt add adds sub "
            "subs cmp cmn cbz cbnz it ite itt orr orrs and ands eor eors bic bics lsl lsls lsr lsrs asr asrs "
            "mul muls udiv sdiv uxtb uxth sxtb sxth tst nop tbb tbh ldm ldmia stm stmia stmdb mvn mvns rsb rsbs "
            "bfi ubfx sbfx mla mls adr cpsid cpsie dsb isb dmb clz rev umull smull neg negs ldrd strd").split())
COND = r"(eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)$"

# Reconstructed loads whose literal no silicon-read ldr happens to share, each
# checked by hand (section 35): the loaded value fits its use.
REVIEWED_LITERALS = {
    0x08003220: "CAN1_BASE for the CAN_Transmit call at 0x08003222",
    0x08004E24: "GPIOA_BASE, first compare of GPIO_DeInit's port chain",
    0x0800621E: "flash function-pointer table 0x0800B988 for the blx dispatch at 0x08006224",
    0x08007620: "GPIOA_BASE for GPIO_Init (0x08004EE0)",
    0x08007634: "GPIOB_BASE for GPIO_Init (0x08004EE0)",
}


def norm(m):
    return m.lower().replace(".w", "").replace(".n", "")


def expected_mnemonics(desc):
    out = []
    for part in re.sub(r"\(.*?\)", "", desc).split("/"):
        tok = part.split()
        if not tok:
            continue
        t = norm(tok[0].rstrip(","))
        if t in MNEM or (t.startswith("b") and re.sub(COND, "", t[1:]) == "" and len(t) > 1):
            out.append(t)
    return out


def load_map(tool, var):
    spec = importlib.util.spec_from_file_location("m_" + var, os.path.join(ROOT, "tools", tool))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return getattr(mod, var)


def check_annotations(img, base, pmap):
    bad = []
    for addr, (word, desc) in sorted(pmap.items()):
        cur = struct.unpack_from("<I", img, addr - base)[0]
        if cur != word:
            bad.append(f"0x{addr:08X}: image 0x{cur:08X} != map 0x{word:08X} (regenerate the image)")
            continue
        exp = expected_mnemonics(desc)
        if not exp:
            continue
        ok = False
        for start in (addr - 2, addr):
            o = start - base
            got = [norm(i.mnemonic) for i in md.disasm(img[o:o + 10], start)
                   if i.address < addr + 4 and i.address + i.size > addr]
            if all(any(g == e or g.startswith(e) or e.startswith(g) for g in got) for e in exp):
                ok = True
                break
        if not ok:
            bad.append(f"0x{addr:08X}: decodes to {got}, annotation says {exp} -- {desc}")
    return bad


def bl_target(addr, h1, h2):
    if (h1 & 0xF800) != 0xF000 or (h2 & 0xD000) != 0xD000:
        return None
    s = (h1 >> 10) & 1
    i1 = 1 - (((h2 >> 13) & 1) ^ s)
    i2 = 1 - (((h2 >> 11) & 1) ^ s)
    off = (s << 24) | (i1 << 23) | (i2 << 22) | ((h1 & 0x3FF) << 12) | ((h2 & 0x7FF) << 1)
    if s:
        off -= 1 << 25
    return addr + 4 + off


def ends_function(h):
    # bx lr / bx rN, pop {..., pc}, b.n, nop, zero padding
    return (h & 0xFF87) == 0x4700 or (h & 0xFF00) == 0xBD00 or (h & 0xF800) == 0xE000 or h in (0xBF00, 0)


def ends_before(hw, o):
    # The instruction ending at offset o: a 16-bit terminator, or pop.w {..., pc}
    return ends_function(hw(o - 2)) or (o >= 4 and hw(o - 4) == 0xE8BD and hw(o - 2) & 0x8000)


def is_push(h):
    return (h & 0xFE00) == 0xB400 or h == 0xE92D


def is_data(addr, pmap):
    for a in (addr & ~3, (addr & ~3) - 4):
        if a in pmap and re.search(r"literal|address|table|pool|data", pmap[a][1], re.I):
            return True
    return False


def check_calls(img, raw, base, pmap):
    gap = [img[i] != raw[i] for i in range(len(img))]
    hw = lambda o: img[o] | (img[o + 1] << 8)
    hws = lambda o: img[o + 1] | (img[o] << 8)

    # 1. Collect vector-table exception and interrupt handler entries
    vectors = set()
    for v in range(4, min(len(img), 0x150), 4):
        w = struct.unpack_from("<I", img, v)[0]
        if base <= (w & ~1) < base + len(img) and (w & 1):
            vectors.add(w & ~1)

    known = set()
    for o in range(0, len(img) - 3, 2):
        if not any(gap[o:o + 4]):
            t = bl_target(base + o, hw(o), hw(o + 2))
            if t is not None and base <= t < base + len(img):
                known.add(t)
    bad = []
    for o in range(0, len(img) - 3, 2):
        t0 = bl_target(base + o, hw(o), hw(o + 2))
        if not any(gap[o:o + 4]) or t0 in known:
            continue
        # Flag reconstructed BLs targeting exception/interrupt handlers
        if t0 is not None and t0 in vectors:
            bad.append(f"0x{base + o:08X}: reconstructed BL targets vector-table handler 0x{t0:08X} "
                       f"(vector handlers must not be called directly)")
        for h1, h2 in ((hws(o), hw(o + 2)), (hw(o), hws(o + 2)), (hws(o), hws(o + 2))):
            t = bl_target(base + o, h1, h2)
            if t in known:
                bad.append(f"0x{base + o:08X}: byte-swapped BL to 0x{t:08X}")
                break
        else:
            if t0 is not None and base < t0 < base + len(img) and not (
                    is_push(hw(t0 - base)) or ends_before(hw, t0 - base)):
                bad.append(f"0x{base + o:08X}: BL to 0x{t0:08X}, which no silicon-read code calls "
                           f"and which isn't a function entry")
    tables = {}
    for o in range(0x150, len(img) - 3, 4):
        w = struct.unpack_from("<I", img, o)[0]
        if not any(gap[o:o + 4]) and w & 1 and base < w < base + len(img):
            tables.setdefault(w & ~1, o)
    for t, at in sorted(tables.items()):
        o = t - base - 2
        if any(gap[o:o + 2]) and not ends_before(hw, o + 2) and not is_data(base + o, pmap):
            bad.append(f"0x{t:08X}: a silicon-read table (0x{base + at:08X}) points here, but the "
                       f"reconstructed halfword before it (0x{hw(o):04X}) doesn't end a function")
    for t in sorted(known):
        o = t - base - 2
        if o >= 0 and any(gap[o:o + 2]) and not ends_before(hw, o + 2) and not is_data(base + o, pmap):
            bad.append(f"0x{t:08X}: called from silicon-read code, but the reconstructed halfword "
                       f"before it (0x{hw(o):04X}) doesn't end a function")
    return bad, len(known)


def is32(h):
    return (h >> 11) in (0x1D, 0x1E, 0x1F)


def ldr_lit(addr, h):
    """Address loaded by a 16-bit `ldr rX, [pc, #imm]`, else None."""
    return ((addr + 4) & ~3) + (h & 0xFF) * 4 if (h & 0xF800) == 0x4800 else None


def check_branches_and_literals(img, raw, base):
    gap = [img[i] != raw[i] for i in range(len(img))]
    hw = lambda o: img[o] | (img[o + 1] << 8)
    bad, lits = [], set()
    for o in range(0, len(img) - 3, 2):
        if any(gap[o:o + 2]):
            continue
        a = ldr_lit(base + o, hw(o))
        if a is not None:
            lits.add(a)
        for i in md.disasm(img[o:o + 4], base + o, 1):
            if any(gap[o:o + i.size]) or not re.fullmatch(r"(b|bl|cbn?z|b" + COND[1:-2] + r")(\.w|\.n)?", i.mnemonic):
                continue
            m_addrs = re.findall(r"0x[0-9a-fA-F]+", i.op_str)
            if not m_addrs:
                continue
            t = int(m_addrs[-1], 16) - base
            if 4 <= t < len(img) - 2 and any(gap[t - 2:t + 2]) and is32(hw(t - 2)) and not is32(hw(t - 4)):
                bad.append(f"0x{base + o:08X}: silicon-read {i.mnemonic} to 0x{base + t:08X} lands on the second "
                           f"halfword of a reconstructed 32-bit instruction")
    for o in range(0, len(img) - 1, 2):
        a = ldr_lit(base + o, hw(o))
        if a is not None and any(gap[o:o + 2]) and a not in lits and base + o not in REVIEWED_LITERALS:
            bad.append(f"0x{base + o:08X}: reconstructed ldr loads 0x{a:08X}, which no silicon-read ldr uses")
    return bad


def check_straddles(img, raw, base, pmap):
    from capstone import CS_MODE_MCLASS
    mdm = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)  # mrs/msr decode
    gap = [img[i] != raw[i] for i in range(len(img))]
    hw = lambda o: img[o] | (img[o + 1] << 8)
    bad = []
    for o in range(4, len(img) - 2, 2):
        if not gap[o] or any(gap[o - 2:o]) or not is32(hw(o - 2)) or is32(hw(o - 4)) or is_data(base + o, pmap):
            continue
        ins = next(mdm.disasm(img[o - 2:o + 2], base + o - 2, 1), None)
        if ins is None:
            bad.append(f"0x{base + o - 2:08X}: silicon-read 32-bit prefix plus reconstructed halfword does not decode")
            continue
        off = re.search(r"\[sp, #(0x[0-9a-fA-F]+|\d+)\]", ins.op_str)
        if (re.fullmatch(r"(ldr|str)[bh]?(\.w)?", ins.mnemonic) and ins.op_str.startswith("pc,")) or \
                (off and int(off.group(1), 0) > 0x200):
            bad.append(f"0x{base + o - 2:08X}: silicon-read 32-bit prefix plus reconstructed halfword decodes as "
                       f"`{ins.mnemonic} {ins.op_str}` -- patch likely written one halfword too late")
    return bad


def main():
    failed = False
    for name, stem, tool, var, base in TARGETS:
        img = open(os.path.join(DUMPS, stem + "_reconstructed.bin"), "rb").read()
        raw = open(os.path.join(DUMPS, stem + "_raw.bin"), "rb").read()
        if hasattr(md, "load_image"):
            md.load_image(img, base)
        pmap = load_map(tool, var)
        ann = check_annotations(img, base, pmap)
        calls, nknown = check_calls(img, raw, base, pmap)
        calls += check_branches_and_literals(img, raw, base)
        calls += check_straddles(img, raw, base, pmap)
        print(f"{name}: annotation check {len(ann)} flagged; call-target check {len(calls)} flagged "
              f"({nknown} silicon-read call targets)")
        for line in ann + calls:
            print("   " + line)
        failed |= bool(ann or calls)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
