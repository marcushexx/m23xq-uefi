#!/bin/bash
# Runs in WSL: builds the touch module against ~/k74/linux-7.4. usage: build_ts.sh <session folder>
export LD_LIBRARY_PATH=~/m23-tools/root/usr/lib/x86_64-linux-gnu PATH=~/m23-tools/root/usr/bin:$PATH ARCH=arm64 LLVM=1
rm -rf ~/k74/ts; cp -r "$1/port/m23_nvt_ts" ~/k74/ts; make -C ~/k74/linux-7.4 M=$HOME/k74/ts W=1 modules 2>&1 | grep -vE 'Entering|Leaving'
[ -f ~/k74/ts/m23_nvt_ts.ko ] && llvm-strip -g ~/k74/ts/m23_nvt_ts.ko && cp ~/k74/ts/m23_nvt_ts.ko "$1/port/" && ls -l "$1/port/m23_nvt_ts.ko"
