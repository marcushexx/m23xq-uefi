#!/bin/bash
# WSL: builds m23d3d.dll (Direct3D 10 on the Adreno 619, Windows ARM64) and d3dtest.exe. $1 = session folder as /mnt/..., needs ~/mtools (env.sh, aarch64.ini) and ~/mesa/mesa-26.0.8 with the WDK headers in include/winddk
set -e -o pipefail; . ~/mtools/env.sh; cd ~/mesa/mesa-26.0.8; B=~/mesa/f-aarch64; K="$1/port/m23d3d/pakiet"
python3 "$1/port/m23d3d/patch_mesa.py" . "$1/port/m23d3d"
# hardware structures are packed the Unix way: no Microsoft bitfield layout
[ -f ~/mtools/f-aarch64.ini ] || sed "s/^endian.*/&\n[built-in options]\nc_args = ['-mno-ms-bitfields']\ncpp_args = ['-mno-ms-bitfields']/" ~/mtools/aarch64.ini > ~/mtools/f-aarch64.ini
[ -f $B/build.ninja ] || meson setup $B --cross-file ~/mtools/f-aarch64.ini --wrap-mode=nodownload -Dgallium-drivers=softpipe,freedreno -Dgallium-d3d10umd=true -Dvulkan-drivers= -Dplatforms=windows -Dopengl=false -Dgles1=disabled -Dgles2=disabled -Dglx=disabled -Degl=disabled -Dllvm=disabled -Dzlib=disabled -Dzstd=disabled -Dexpat=disabled -Dxmlconfig=disabled -Dshader-cache=disabled -Dgallium-va=disabled -Dbuild-tests=false -Dbuildtype=release
ninja -C $B src/gallium/targets/d3d10umd/libgallium_d3d10.dll > /tmp/m23nin.log || { grep -E "error|FAILED|undefined" /tmp/m23nin.log | head -20; echo "STOP: biblioteka sie nie zbudowala"; exit 1; }; tail -1 /tmp/m23nin.log; llvm-strip -o "$K/m23d3d.dll" $B/src/gallium/targets/d3d10umd/libgallium_d3d10.dll
aarch64-w64-mingw32-clang++ -O2 -s -static -o "$K/d3dtest.exe" "$1/port/m23d3d/d3dtest.cpp" -ld3d11 -ldxgi -ld3dcompiler_47 -luuid
aarch64-w64-mingw32-clang++ -O2 -s -static -o "$K/d3dwin.exe" "$1/port/m23d3d/d3dwin.cpp" -ld3d11 -ldxgi -ld3dcompiler_47 -luuid -lgdi32 -luser32
aarch64-w64-mingw32-clang++ -O2 -s -static -Wno-everything -o "$K/d3ddesk.exe" "$1/port/m23d3d/d3ddesk.cpp" -ld3d11 -ld2d1 -ldwrite -ldxgi -ldxguid -luuid -lole32
grep -q 'mno-ms-bitfields' $B/build.ninja || { echo 'STOP: zly uklad pol bitowych'; exit 1; }; llvm-readobj --file-headers "$K/m23d3d.dll" | grep Machine; llvm-readobj --coff-imports "$K/m23d3d.dll" | grep '  Name:' | grep -v api-ms | tr '\n' ' '; echo D3D_BUDOWA_OK
