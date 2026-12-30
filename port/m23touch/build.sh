#!/bin/bash
# In WSL: build.sh <wdk c dir> <Windows Kits/10> <MSVC dir> <firmware> <out dir>
set -e; W=$1 K=$2/Include/10.0.26100.0 M=$3 O=$5; I=$W/Include/10.0.26100.0; L=$W/Lib/10.0.26100.0/km/ARM64; F=$W/Lib/wdf/kmdf/ARM64/1.31; mkdir -p "$O"
python3 -c "import sys;d=open(sys.argv[1],'rb').read();print('const unsigned char m23_fw[]={'+','.join(map(str,d))+'};const unsigned int m23_fw_size=%d;'%len(d))" "$4" > "$O/fw.c"
C=(clang-cl --target=aarch64-pc-windows-msvc /nologo /c /O2 /W3 /kernel /GS- /Zl /Oi /D_ARM64_ /DARM64 /D_WIN64 /D_KERNEL_MODE=1 /DNTDDI_VERSION=0x0A00000C /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /DKMDF_VERSION_MAJOR=1 /DKMDF_VERSION_MINOR=31 /DDEPRECATE_DDK_FUNCTIONS=1 -Wno-everything -Werror=implicit-function-declaration -Werror=incompatible-pointer-types -Werror=int-conversion -Wuninitialized -Wsometimes-uninitialized -Xclang -fms-compatibility)
for d in "$I/km" "$I/km/crt" "$I/shared" "$K/shared" "$W/Include/wdf/kmdf/1.31" "$M/include"; do [ -d "$d" ] && C+=(-imsvc "$d"); done
for f in m23touch.c nvt.c "$O/fw.c"; do "${C[@]}" "/Fo$O/$(basename ${f%.c}).obj" -- "$f"; done
lld-link /nologo /driver /tsaware:no /subsystem:native,10.0 /machine:arm64 /entry:FxDriverEntry /nodefaultlib /release /osversion:10.0 /version:10.0 "/out:$O/m23touch.sys" "$O"/{m23touch,nvt,fw}.obj "$F/wdfdriverentry.lib" "$F/wdfldr.lib" "$L/ntoskrnl.lib" "$L/hal.lib" "$L/vhfkm.lib" "$L/libcntpr.lib" "$L/bufferoverflowfastfailk.lib"
ls -l "$O/m23touch.sys"; echo BUDOWA_OK
