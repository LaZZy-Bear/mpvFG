#!/usr/bin/env python3
"""Fix swapped color_formats[0] ({0x9e, 0x36} -> {0x36, 0x9e}) and cmp w21, #0x36 in libavcodec.so."""
import os, struct, sys

so = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/apk_ui_work/lib/arm64-v8a/libavcodec.so")
data = bytearray(open(so, "rb").read())

e_phoff = struct.unpack_from("<Q", data, 32)[0]
e_phentsize, e_phnum = struct.unpack_from("<HH", data, 54)
def v2f(vaddr):
    for i in range(e_phnum):
        p_type, p_flags, p_off, p_va, p_pa, p_fsz, p_msz, p_align = struct.unpack_from("<IIQQQQQQ", data, e_phoff + i * e_phentsize)
        if p_type == 1 and p_va <= vaddr < p_va + p_fsz:
            return p_off + (vaddr - p_va)
    raise RuntimeError(f"vaddr 0x{vaddr:x} not mapped")

off_tab = v2f(0x174278)
if bytes(data[off_tab:off_tab+8]) == struct.pack("<ii", 0x9e, 0x36):
    data[off_tab:off_tab+8] = struct.pack("<ii", 0x36, 0x9e)

off_cmp = v2f(0x7e82d8)
if struct.unpack_from("<I", data, off_cmp)[0] == 0x71027abf:
    struct.pack_into("<I", data, off_cmp, 0x7100dabf)

open(so, "wb").write(data)
print(f"Patched P010 hardware decode fix into {so}")
