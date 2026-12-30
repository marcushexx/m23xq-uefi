#!/usr/bin/env python3
"""Build Binaries/m23xq for Mu-Silicium from the phone's OWN xbl.img (local use only, never redistribute).

The layout and INF files follow Binaries/kiev; only drivers this port needs are taken, matched by FILE_GUID.
usage: extract_drivers.py <xbl.img> <Mu-Silicium>"""
import re, shutil, struct, sys, uuid, zlib
from pathlib import Path

xbl, mu = Path(sys.argv[1]).read_bytes(), Path(sys.argv[2])
kiev, out = mu / "Binaries/kiev", mu / "Binaries/m23xq"
files = {}


def sections(b):
    o, res = 0, {}
    while o + 4 <= len(b):
        size, kind, h = int.from_bytes(b[o:o + 3], "little"), b[o + 3], 4
        if size == 0xFFFFFF:
            size, h = struct.unpack_from("<I", b, o + 4)[0], 8
        if size < h or o + size > len(b):
            break
        p = b[o + h:o + size]
        if kind == 0x02:  # GUIDed section; Qualcomm's one holds plain gzip
            inner = p[struct.unpack_from("<H", p, 16)[0] - h:]
            if inner[:2] == b"\x1f\x8b":
                inner = zlib.decompressobj(31).decompress(inner)
            res.update(sections(inner))
        elif kind == 0x17:
            volume(p)
        elif kind == 0x15:
            res["ui"] = p.decode("utf-16le").rstrip("\0")
        elif kind in (0x10, 0x13, 0x19):
            res[{0x10: "pe", 0x13: "depex", 0x19: "raw"}[kind]] = p
        o = (o + size + 3) & ~3
    return res


def volume(b):
    if b[40:44] != b"_FVH":
        return
    length, (hlen,), (ext,) = struct.unpack_from("<Q", b, 32)[0], struct.unpack_from("<H", b, 48), struct.unpack_from("<H", b, 52)
    o = (ext + struct.unpack_from("<I", b, ext + 16)[0] + 7) & ~7 if ext else hlen
    while o + 24 <= min(length, len(b)) and b[o:o + 24] != b"\xff" * 24:
        size, h = int.from_bytes(b[o + 20:o + 23], "little"), 24
        if b[o + 19] & 1:
            size, h = struct.unpack_from("<Q", b, o + 24)[0], 32
        if size < h:
            break
        if b[o + 18] != 0xF0:
            files[str(uuid.UUID(bytes_le=b[o:o + 16]))] = sections(b[o + h:o + size])
        o = (o + size + 7) & ~7


for m in re.finditer(b"_FVH", xbl):
    volume(xbl[m.start() - 40:])
if out.exists():
    sys.exit(f"{out} juz istnieje")

n, missing = 0, []
for inf in sorted((kiev / "QcomPkg").rglob("*.inf")):
    t = inf.read_text(encoding="utf-8")
    f = files.get(re.search(r"FILE_GUID\s*=\s*(\S+)", t)[1].lower())
    if not f or f.get("pe", b"")[:2] != b"MZ":
        missing.append(inf.stem)
        continue
    d = out / inf.parent.relative_to(kiev)
    d.mkdir(parents=True, exist_ok=True)
    t = t.replace(".patched.efi", ".efi")
    pe = re.search(r"PE32\|(\S+?)\|", t)[1]
    (d / pe).write_bytes(f["pe"])
    dep = re.search(r"DXE_DEPEX\|(\S+?)\|", t)
    if dep:
        (d / dep[1]).write_bytes(f.get("depex") or b"\x06\x08")  # TRUE END
    (d / inf.name).write_text(t, encoding="utf-8", newline="\n")
    n += 1
raw = {f["ui"]: f["raw"] for f in files.values() if "ui" in f and "raw" in f}
(out / "RawFiles").mkdir(parents=True)
for name in ("SecParti.cfg", "uefipil.cfg", "uefiplat.cfg"):
    (out / "RawFiles" / name).write_bytes(raw[name])
print(f"OK: {out}, sterownikow {n}; w xbl brak: {', '.join(missing) or '-'}")
