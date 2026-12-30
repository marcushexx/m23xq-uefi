#!/bin/bash
# In WSL: build.sh <wdk c dir> <Windows Kits/10> <MSVC dir> <out dir>
set -e; W=$1 K=$2/Include/10.0.26100.0 M=$3 O=$4; I=$W/Include/10.0.26100.0; L=$W/Lib/10.0.26100.0/km/ARM64; mkdir -p "$O"
C=(clang-cl --target=aarch64-pc-windows-msvc /nologo /c /O2 /W3 /kernel /GS- /Zl /Oi /D_ARM64_ /DARM64 /D_WIN64 /D_KERNEL_MODE=1 /DNTDDI_VERSION=0x0A00000C /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 -Wno-everything -Werror=implicit-function-declaration -Werror=incompatible-pointer-types -Werror=int-conversion -Wuninitialized -Wsometimes-uninitialized -Xclang -fms-compatibility)
for d in "$I/km" "$I/km/crt" "$I/shared" "$K/shared" "$M/include"; do [ -d "$d" ] && C+=(-imsvc "$d"); done
for f in m23twrp twrp; do "${C[@]}" "/Fo$O/$f.obj" -- "$f.c"; done
lld-link /nologo /driver /tsaware:no /subsystem:native,10.0 /machine:arm64 /entry:DriverEntry /nodefaultlib /release /osversion:10.0 /version:10.0 "/out:$O/m23twrp.sys" "$O"/{m23twrp,twrp}.obj "$L/ntoskrnl.lib" "$L/hal.lib" "$L/libcntpr.lib" "$L/bufferoverflowfastfailk.lib"
ls -l "$O/m23twrp.sys"; echo BUDOWA_OK
