#!/bin/sh
# boot.sh - Builds the compiler where there is none yet, or installs it.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   sh boot.sh                     makes out/max/melo
#   sh boot.sh install [PREFIX]    copies it to PREFIX, which is /usr/local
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
  cp "out/max/melo$exe" "$to/bin/melo$exe"
  cp "out/lib/$lib" "$to/lib/$lib"

  for cask in std/*/; do
    mkdir -p "$to/share/melo/$cask"
    cp -R "$cask/src" "$cask/cask.melo" "$to/share/melo/$cask"
  done

  exit
fi

# 1. The compiler in C, and its part for LLVM.
first=out/boot
mkdir -p $first/obj out/first
rm -rf $first/std
cp -R std $first/std

include=$("$LLVM_CONFIG" --includedir)
libs=$("$LLVM_CONFIG" --libdir)
paths="-I$include -L$libs ${LLD:+-I$LLD/include -L$LLD/lib}"
stamp=$(cat melo.c cask/llvm/cpp/* | cksum | tr ' ' .)
parts="-llldELF -llldMinGW -llldCOFF -llldMachO -llldWasm -llldCommon"
own="-ldl -lm -lpthread"
link="-rdynamic"
module="-Wl,-rpath,$libs"

case $(uname -s) in
  MINGW* | MSYS* | UCRT*)
    own="-lpsapi -D__USE_MINGW_ANSI_STDIO=1"
    link="-Wl,--export-all-symbols,--out-implib,$first/libmelo.a"
    module="$first/libmelo.a -lz -lzstd"
    ;;
  Darwin) module="$module -undefined dynamic_lookup" ;;
  FreeBSD) own="-lm -lpthread -I/usr/local/include" ;;
esac

# shellcheck disable=SC2086 # these are lists of flags
{
  $CC -std=gnu17 -O1 -w -Icask/llvm/cpp -D_GNU_SOURCE -DMELO_STAMP="\"$stamp\"" $CFLAGS \
    -o $first/melo$exe melo.c $link $own

  for file in cask/llvm/cpp/*.cc; do
    $CXX -std=c++20 -O1 -w -fPIC -fno-rtti -fno-exceptions -Icask/llvm/cpp $paths -c \
      -o "$first/obj/$(basename "$file" .cc).o" "$file" &
  done

  wait
  $CXX -shared -o $first/$lib $first/obj/*.o $paths $parts \
    $("$LLVM_CONFIG" --libs) $module
}

# 2. With it, the one in Melo and the part for LLVM of this one.
$first/melo build -k melo -o dev -p out/first/melo$exe
(cd cask/llvm && ../../$first/melo run build.me > /dev/null)

# 3. That one builds itself.
out/first/melo build -k melo
