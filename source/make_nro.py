"""Turns the linked ARM shared object into an NRO (same layout as FocusMode_v2's make_nro.py) and checks it.
Differences from v2: nn::fs write imports are allowed, and only the exports this plugin has are required."""
import struct
import sys

PAGE = 0x1000
RELATIVE, GLOB_DAT, JUMP_SLOT, ABS32 = 23, 21, 22, 2


def main(elf_path, nro_path):
    elf = open(elf_path, "rb").read()
    assert elf[:6] == b"\x7fELF\x01\x01" and struct.unpack_from("<H", elf, 18)[0] == 40, "not 32-bit ARM"
    shoff, = struct.unpack_from("<I", elf, 32)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", elf, 46)
    heads = [struct.unpack_from("<10I", elf, shoff + i * shentsize) for i in range(shnum)]
    names = heads[shstrndx][4]
    sec = {}
    for h in heads:
        end = elf.index(b"\0", names + h[0])
        sec[elf[names + h[0]:end].decode()] = {"type": h[1], "flags": h[2], "addr": h[3], "off": h[4], "size": h[5]}

    loaded = {n: s for n, s in sec.items() if s["flags"] & 2}
    ro, data = sec[".rodata"]["addr"], sec[".data"]["addr"] if ".data" in sec else sec[".dynamic"]["addr"]
    image_end = max(s["addr"] + s["size"] for s in loaded.values() if s["type"] != 8)
    image_end = (image_end + PAGE - 1) & ~(PAGE - 1)
    bss_end = max(s["addr"] + s["size"] for s in loaded.values())
    bss = max(0, (bss_end - image_end + PAGE - 1) & ~(PAGE - 1))
    image = bytearray(image_end)
    for s in loaded.values():
        if s["type"] != 8:  # not .bss
            image[s["addr"]:s["addr"] + s["size"]] = elf[s["off"]:s["off"] + s["size"]]

    mod0 = ro  # "MOD0", then the dynamic section's offset from MOD0
    image[mod0:mod0 + 4] = b"MOD0"
    struct.pack_into("<i", image, mod0 + 4, sec[".dynamic"]["addr"] - mod0)
    struct.pack_into("<I", image, 4, mod0)
    image[0x10:0x14] = b"NRO0"
    struct.pack_into("<I", image, 0x18, image_end)
    struct.pack_into("<6I", image, 0x20, 0, ro, ro, data - ro, data, image_end - data)
    struct.pack_into("<I", image, 0x38, bss)

    dynsym, dynstr = sec[".dynsym"], sec[".dynstr"]["addr"]
    imports, exports = [], []
    for i in range(1, dynsym["size"] // 16):
        name, value, _, _, _, shndx = struct.unpack_from("<IIIBBH", image, dynsym["addr"] + i * 16)
        text = image[dynstr + name:image.index(0, dynstr + name)].decode()
        (exports if shndx else imports).append(text)
    bad = [n for n in imports if not n.startswith(("forge_", "ig", "Im", "_ZN2nn2fs"))]
    assert not bad, f"unexpected imports: {bad}"
    for wanted in ("forge_onLoad", "forge_onInit", "forge_onImGuiFreeRender", "purplelib_on_register"):
        assert wanted in exports, f"missing export {wanted}"
    for n, s in sec.items():
        if s["type"] == 9 and s["flags"] & 2:
            for i in range(s["size"] // 8):
                off, info = struct.unpack_from("<II", image, s["addr"] + i * 8)
                assert info & 0xFF in (RELATIVE, GLOB_DAT, JUMP_SLOT, ABS32), f"relocation {info & 0xFF}"
                assert off < image_end + bss
    open(nro_path, "wb").write(image)
    print(f"{nro_path}: {image_end} bytes, bss {bss}, {len(imports)} imports, exports {sorted(exports)}")


if __name__ == "__main__":
    main(*sys.argv[1:])
