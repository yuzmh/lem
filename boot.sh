#!/bin/sh
# boot.sh - Builds the compiler where there is none yet, or installs it.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   sh boot.sh                     makes out/max/melo
#   sh boot.sh install [PREFIX]    copies it to PREFIX, which is /usr/local
#
# The compiler is in Melo. The first one is a file in C, which an older Melo
# wrote: `boot.sum` says which one, and out/boot/melo-SYSTEM.c.gz can be there
# already. MELO names a compiler to use in its place.
#
# CC and CXX name the compilers for C and C++, LLVM_CONFIG that of LLVM 23, and
# LLD the folder with `lib` and `include` of LLD if it is not with LLVM.

set -e
cd "$(dirname "$0")"

: "${CC:=cc}" "${CXX:=c++}" "${LLVM_CONFIG:=llvm-config}"
export CC CXX LLVM_CONFIG

exe= lib=libmelogen.so

case $(uname -s) in
  MINGW* | MSYS* | UCRT*) exe=.exe lib=libmelogen.dll ;;
esac

if [ "$1" = install ]; then
  to=${2:-/usr/local}
  mkdir -p "$to/bin" "$to/lib" "$to/share/melo"

  # A file that an older version had would be a part of its cask.
  rm -rf "$to/share/melo/std"
  cp "out/max/melo$exe" "out/max/melo-lsp$exe" "$to/bin"
  cp "out/lib/$lib" "$to/lib/$lib"

  for cask in std/*/; do
    mkdir -p "$to/share/melo/$cask"
    cp -R "$cask/src" "$cask/cask.melo" "$to/share/melo/$cask"
  done

  exit
fi

from=https://github.com/yuzmh/melo/releases/download/boot
own=-lm
arch=$(uname -m)

case $(uname -s) in
  MINGW* | MSYS* | UCRT*) system=windows-x86_64-gnu ;;
  Darwin) system=macos-aarch64 ;;
  FreeBSD) system=freebsd-x86_64 own="-lm -lpthread" ;;
  *) system=linux-$arch ;;
esac

# Make the program $2 of the file $1.
make() {
  "$CC" -O0 -w -ffp-contract=off "$1" -o "$2$exe" $own
}

mkdir -p out/boot out/first out/max

# 1. An older compiler.
if [ -z "$MELO" ]; then
  MELO=out/boot/old$exe
  file=melo-$system.c.gz

  if ! [ -f "out/boot/$file" ]; then
    curl -fsSL "$from/$file" -o "out/boot/$file"
  fi

  sum=sha256sum
  command -v $sum > /dev/null || sum="shasum -a 256"
  (cd out/boot && grep " $file\$" ../../boot.sum | $sum -c -) > /dev/null
  gzip -dc "out/boot/$file" > out/boot/old.c
  make out/boot/old.c out/boot/old
fi

# 2. It writes this one as C, and the program that builds the part for LLVM.
#    The script of `llvm` would need LLVM, so this copy is without it.
mkdir -p out/boot/all
cp -R cask cask.melo out/boot/all
rm out/boot/all/cask/llvm/build.me
MELO=$(cd "$(dirname "$MELO")" && pwd)/$(basename "$MELO")
(cd out/boot/all && "$MELO" build -b c -k melo -p ../melo.c)
"$MELO" build -b c -o dev -p out/boot/llvm.c cask/llvm/build.me
make out/boot/llvm.c out/boot/llvm &
make out/boot/melo.c out/boot/melo
wait
(cd cask/llvm && ../../out/boot/llvm$exe > /dev/null)

# 3. That one builds itself, with all checks and without.
out/boot/melo$exe build -k melo -o dev -p out/first/melo$exe
out/first/melo$exe build -k melo
out/max/melo$exe build -k lsp
