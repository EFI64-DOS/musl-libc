#!/bin/sh
# SPDX-License-Identifier: MIT
# Build a stock SysV musl interpreter separately from the MS ABI SDK.
set -eu
cd "$(dirname "$0")/.."
out=${1:-build/linux-ports}
mkdir -p "$out/linuxmusl" "$out/guest/usr/lib" "$out/guest/usr/share/licenses/linux-musl"
src=$(python3 -c 'import os,sys; print(os.path.relpath(".",sys.argv[1]))' "$out/linuxmusl")
cd "$out/linuxmusl"
CC="clang --target=x86_64-linux-musl -fuse-ld=lld -Wno-unused-command-line-argument" \
AR=llvm-ar RANLIB=llvm-ranlib "$src/musl-libc/upstream/configure" \
    --target=x86_64-linux-musl --disable-shared --enable-static --disable-optimize CFLAGS="-fPIC -O1"
make -j"${JOBS:-8}" install-headers DESTDIR=installed prefix=
clang --target=x86_64-linux-musl -isystem installed/include -fPIC -c \
    "$src"/llvm/upstream/compiler-rt/lib/builtins/mul[dsx]c3.c
make -j"${JOBS:-8}" lib/libc.so lib/libc.a lib/crt1.o lib/crti.o lib/crtn.o \
    lib/libcrypt.a lib/libm.a lib/libpthread.a lib/libdl.a lib/libutil.a lib/librt.a \
    LIBCC="muldc3.o mulsc3.o mulxc3.o"
if [ ! -e installed/lib ]; then ln -s ../lib installed/lib; fi
cp lib/libc.so ../guest/usr/lib/ld-musl-x86_64.so.1
chmod 755 ../guest/usr/lib/ld-musl-x86_64.so.1
cp "$src/musl-libc/upstream/COPYRIGHT" ../guest/usr/share/licenses/linux-musl/
cp "$src/llvm/upstream/compiler-rt/LICENSE.TXT" ../guest/usr/share/licenses/linux-musl/compiler-rt.txt
