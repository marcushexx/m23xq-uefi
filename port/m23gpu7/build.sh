#!/bin/bash
# In WSL: build.sh <wdk c dir> <Windows Kits/10> <MSVC dir> <out dir>
set -e; W=$1 K=$2/Include/10.0.26100.0 M=$3 O=$4; I=$W/Include/10.0.26100.0; L=$W/Lib/10.0.26100.0/km/ARM64; mkdir -p "$O"
C=(clang-cl --target=aarch64-pc-windows-msvc /nologo /c /O2 /W3 /kernel /GS- /Zl /Oi /D_ARM64_ /DARM64 /D_WIN64 /D_KERNEL_MODE=1 /DNTDDI_VERSION=0x0A00000C /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 -Wno-everything -Werror=implicit-function-declaration -Werror=incompatible-pointer-types -Werror=int-conversion -Wuninitialized -Wsometimes-uninitialized -Xclang -fms-compatibility)
for d in "$I/km" "$I/km/crt" "$I/shared" "$K/shared" "$M/include"; do [ -d "$d" ] && C+=(-imsvc "$d"); done
for f in m23gpu7 gx; do "${C[@]}" "/Fo$O/$f.obj" -- "$f.c"; done
lld-link /nologo /driver /tsaware:no /subsystem:native,10.0 /machine:arm64 /entry:DriverEntry /nodefaultlib /release /osversion:10.0 /version:10.0 "/out:$O/m23gpu7.sys" "$O"/{m23gpu7,gx}.obj "$L/ntoskrnl.lib" "$L/hal.lib" "$L/libcntpr.lib" "$L/bufferoverflowfastfailk.lib"
U=(clang-cl --target=aarch64-pc-windows-msvc /nologo /c /O2 /W3 /GS- /Zl /DARM64 /D_ARM64_ /D_WIN64 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0A00 -Wno-everything -Werror=implicit-function-declaration -Werror=incompatible-pointer-types -Werror=int-conversion -Wuninitialized)
for d in "$K/ucrt" "$K/shared" "$K/um" "$M/include"; do U+=(-imsvc "$d"); done
"${U[@]}" "/Fo$O/trojkat.obj" -- trojkat.c; T="$2/Lib/10.0.26100.0/um/arm64"
lld-link /nologo /subsystem:windows /machine:arm64 /entry:Main /nodefaultlib /release "/out:$O/trojkat.exe" "$O/trojkat.obj" "$T/kernel32.Lib" "$T/User32.Lib" "$T/Gdi32.Lib"
ls -l "$O/m23gpu7.sys" "$O/trojkat.exe"; echo BUDOWA_OK
