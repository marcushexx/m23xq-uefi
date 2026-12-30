#!/usr/bin/env python3
"""Create Platforms/Samsung/m23xqPkg in a Mu-Silicium checkout, derived from kievPkg (same SM7225 SoC)."""
import argparse, re, shutil, sys
from pathlib import Path

ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument("mu", type=Path, help="path to the Mu-Silicium checkout")
ap.add_argument("--binaries", default="m23xq", help="folder in Binaries/ to take drivers from (default: m23xq, made by extract_drivers.py)")
ap.add_argument("--enable-ufs", action="store_true", help="include UFSDxe, so UEFI can READ internal storage")
a = ap.parse_args()

port = Path(__file__).resolve().parent.parent / "port"
src, dst = a.mu / "Platforms/Motorola/kievPkg", a.mu / "Platforms/Samsung/m23xqPkg"
if not src.is_dir():
    sys.exit(f"brak szablonu: {src}")
if not (a.mu / "Binaries" / a.binaries).is_dir():
    sys.exit(f"brak Binaries/{a.binaries} - najpierw uruchom tools/extract_drivers.py")
if dst.exists():
    sys.exit(f"{dst} juz istnieje - usun go sam, jesli chcesz zaczac od nowa")

shutil.copytree(src, dst)
for f in list(dst.glob("kiev.*")):
    f.rename(f.with_name("m23xq" + f.suffix))

def write(p, t):
    p.write_text(t, encoding="utf-8", newline="\n")

def sub1(pat, rep, t):
    t, n = re.subn(pat, rep, t)
    if n == 0:
        sys.exit(f"szablon sie zmienil, nie znaleziono: {pat}")
    return t

for f in dst.rglob("*"):
    if not f.is_file():
        continue
    t = f.read_text(encoding="utf-8")
    t = t.replace("Binaries/kiev/", "@BIN@/").replace("Platforms/Motorola", "Platforms/Samsung")
    t = t.replace("Silicium-ACPI/Platforms/Motorola", "Silicium-ACPI/Platforms/Samsung")
    t = t.replace("kiev", "m23xq").replace("@BIN@", f"Binaries/{a.binaries}")
    if f.suffix == ".inc":
        keep = []
        for line in t.splitlines():
            # Motorola boot-mode, utags and A/B drivers have no business on a Samsung.
            # Neither does Motorola's battery charger driver: the M23 charges through an sm5714.
            # PILDxe panics unless it can load Samsung's ABL from UFS; this port boots no Qualcomm images.
            if "/MbmPkg/" in line or re.search(r"/(QcomChargerDxe|PILDxe|PILProxyDxe|ADSPDxe)/", line) or (not a.enable_ufs and "/UFSDxe/" in line):
                continue
            keep.append(line)
        t = "\n".join(keep) + "\n"
        t = re.sub(r'FILE FREEFORM = \S+ \{\s*SECTION UI = "(?:QcomChargerCfg\.cfg|BATTERY\.PROVISION)"[^}]*\}\n*', "", t)
    write(f, t)

dsc = dst / "m23xq.dsc"
t = dsc.read_text(encoding="utf-8")
t = sub1(r"(PLATFORM_GUID\s*=\s*)\S+", r"\g<1>5D0B6C1E-7A43-4E0C-9B62-3F1D8A27C4E5", t)
t = sub1(r'(SystemManufacturer\|)"[^"]*"', r'\1"Samsung"', t)
t = sub1(r'(SystemModel\|)"[^"]*"', r'\1"Galaxy M23 5G"', t)
t = sub1(r'(SystemRetailSku\|)"[^"]*"', r'\1"SM-M236B"', t)
t = sub1(r'(SystemBoardModel\|)"[^"]*"', r'\1"Galaxy M23 5G"', t)
t = sub1(r"(PcdFrameBufferWidth\|)\d+", r"\g<1>1080", t)
t = sub1(r"(PcdFrameBufferHeight\|)\d+", r"\g<1>2408", t)
write(dsc, t)

mm = dst / "Library/MemoryMapLib/MemoryMapLib.c"
t = mm.read_text(encoding="utf-8")
ddr = (port / "ddr_regions.inc").read_text(encoding="utf-8")
start, end = t.find("  // DDR Regions"), t.find("  // Other Memory Regions")
if start < 0 or end < 0:
    sys.exit("szablon MemoryMapLib.c sie zmienil - podmien region DDR recznie")
write(mm, t[:start] + ddr + "\n" + t[end:])

cm = dst / "Library/ConfigurationMapLib/ConfigurationMapLib.c"
t = cm.read_text(encoding="utf-8")
# Values from uefiplat.cfg inside the M23's own xbl.
for key, val in (("TzAppsRegnSize", "0x4700000"), ("SecurityFlag", "0xC4"), ("EnableUfsIOC", "0x0")):
    t = sub1(r'(\{"%s",\s*)\w+' % key, r"\g<1>" + val, t)
write(cm, t)

# DEBUG builds: screen log plus a copy in Samsung's reset-proof sec_log buffer.
lib = dst / "Library/SecLogSerialPortLib"
shutil.copytree(a.mu / "Silicon/Silicium/SiliciumPkg/Library/FrameBufferSerialPortLib", lib)
shutil.copy(port / "SecLog.h", lib / "SecLog.h")
(lib / "FrameBufferSerialPortLib.inf").rename(lib / "SecLogSerialPortLib.inf")
t = (lib / "SecLogSerialPortLib.inf").read_text(encoding="utf-8")
t = sub1(r"(BASE_NAME\s*=\s*)\S+", r"\g<1>SecLogSerialPortLib", t)
t = sub1(r"(FILE_GUID\s*=\s*)\S+", r"\g<1>8E1D5B52-6C0F-4F0B-A5C7-2B9E63D1F0A4", t)
write(lib / "SecLogSerialPortLib.inf", t)
c = lib / "FrameBufferSerialPortLib.c"
t = c.read_text(encoding="utf-8")
t = sub1(r'#include "Font.h"\n', '#include "Font.h"\n#include "SecLog.h"\n', t)
t = sub1(r"(  // Get Frame Buffer Memory\n  Status = )", r"  // Keep a copy that survives a reset, before anything here can fail\n  SecLogWrite (Buffer, NumberOfBytes);\n\n\1", t)
write(c, t)
t = dsc.read_text(encoding="utf-8")
t = sub1(r"(  # QCOM Libraries\n)", r"  # Debug Log\n  #\n!if $(TARGET) == DEBUG\n  SerialPortLib|m23xqPkg/Library/SecLogSerialPortLib/SecLogSerialPortLib.inf\n!endif\n\n  #\n\1", t)
write(dsc, t)

# Every GPT repair and FAT write goes through DiskIoDxe. Ours refuses writes, so UEFI cannot alter efs, modemst or a GPT.
ro = dst / "Drivers/DiskIoReadOnlyDxe"
shutil.copytree(a.mu / "Mu_Basecore/MdeModulePkg/Universal/Disk/DiskIoDxe", ro)
inf = ro / "DiskIoDxe.inf"
t = inf.read_text(encoding="utf-8")
t = sub1(r"(BASE_NAME\s*=\s*)\S+", r"\g<1>DiskIoReadOnlyDxe", t)
t = sub1(r"(FILE_GUID\s*=\s*)\S+", r"\g<1>3C5E7A10-94B8-4D0B-8E7F-6A1D2C9B4F53", t)
write(inf, t)
c = ro / "DiskIo.c"
t = c.read_text(encoding="utf-8")
for fn in ("DiskIoWriteDisk", "DiskIo2WriteDiskEx"):
    t = sub1(r"(\n%s \([^{;]*\)\s*\{)" % fn, r"\1\n  // m23xq: internal storage is read-only for UEFI\n  return EFI_WRITE_PROTECTED;\n", t)
write(c, t)
for f in ("APRIORI.inc", "DXE.inc"):
    p = dst / "Include" / f
    write(p, sub1(r"INF MdeModulePkg/Universal/Disk/DiskIoDxe/DiskIoDxe\.inf", "INF m23xqPkg/Drivers/DiskIoReadOnlyDxe/DiskIoDxe.inf", p.read_text(encoding="utf-8")))
t = dsc.read_text(encoding="utf-8")
write(dsc, sub1(r"\[Components\]\n", "[Components]\n  # Storage is read-only for UEFI\n  m23xqPkg/Drivers/DiskIoReadOnlyDxe/DiskIoDxe.inf\n\n", t))

shutil.copy(port / "m23xq.toml", a.mu / "Resources/Configs/m23xq.toml")
gone = [i for f in ("APRIORI.inc", "DXE.inc", "RAW.inc") for i in re.findall(r"Binaries/\S+", (dst / "Include" / f).read_text(encoding="utf-8")) if not (a.mu / i).is_file()]
if gone:
    sys.exit("brakuje plikow: " + ", ".join(sorted(set(gone))))
print(f"OK: {dst}\nsterowniki: Binaries/{a.binaries}, UFSDxe: {'tak' if a.enable_ufs else 'NIE'}")
if not (a.mu / "Resources/DTBs/m23xq.dtb").is_file():
    print("BRAKUJE: Resources/DTBs/m23xq.dtb (dtb wyjety z Twojego stockowego boot.img)")
