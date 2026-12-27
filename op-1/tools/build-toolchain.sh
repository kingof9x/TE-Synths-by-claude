#!/bin/sh
# Builds the Blackfin cross compiler (bfin-elf binutils 2.42 + gcc 12.3.0, C only) that op1r plugins are built with.
# op1r's own toolchain/Dockerfile uses binutils 2.40 and the same gcc. Sources: Ubuntu's archive and the gcc mirror on GitHub.
#   tools/build-toolchain.sh [prefix]      default prefix: $HOME/bfin
# Needs: build-essential flex bison texinfo libgmp-dev libmpfr-dev libmpc-dev curl
set -eu
PREFIX=${1:-$HOME/bfin}
WORK=${BFIN_WORK:-/tmp/bfin-build}
JOBS=${JOBS:-$(nproc)}
if [ -x "$PREFIX/bin/bfin-elf-gcc" ]; then echo "toolchain already at $PREFIX"; exit 0; fi
mkdir -p "$WORK" "$PREFIX"
cd "$WORK"
[ -d binutils ] || { curl -fsSL http://archive.ubuntu.com/ubuntu/pool/main/b/binutils/binutils_2.42.orig.tar.xz -o binutils.tar.xz
    mkdir binutils && tar xJf binutils.tar.xz -C binutils --strip-components=1 && rm binutils.tar.xz; }
[ -d gcc ] || { curl -fsSL https://github.com/gcc-mirror/gcc/archive/refs/tags/releases/gcc-12.3.0.tar.gz -o gcc.tar.gz
    mkdir gcc && tar xzf gcc.tar.gz -C gcc --strip-components=1 && rm gcc.tar.gz; }
mkdir -p bb && cd bb
../binutils/configure --target=bfin-elf --prefix="$PREFIX" --disable-nls --disable-werror --disable-gdb --disable-sim \
    --disable-gdbserver --disable-gprofng --disable-libdecnumber --disable-readline >/dev/null
make -j"$JOBS" MAKEINFO=true >/dev/null
make install MAKEINFO=true >/dev/null
cd ..
PATH=$PREFIX/bin:$PATH; export PATH
mkdir -p bg && cd bg
../gcc/configure --target=bfin-elf --prefix="$PREFIX" --enable-languages=c --without-headers --with-newlib --disable-nls \
    --disable-libssp --disable-libquadmath --disable-libgomp --disable-shared --disable-threads >/dev/null
make -j"$JOBS" all-gcc all-target-libgcc MAKEINFO=true >/dev/null
make install-gcc install-target-libgcc MAKEINFO=true >/dev/null
"$PREFIX/bin/bfin-elf-gcc" --version | head -1
