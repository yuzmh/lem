# What each setting changes, in the code and in the program.

# Compiles FILE to text, which has WANT, and does not have it without a setting.
function(changes file want)
  melo(. 0 build -b asm ${MAX} -x linux/x86_64 -p plain.s ${file})
  melo(. 0 build -b asm ${MAX} -x linux/x86_64 -p main.s ${ARGN} ${file})
  file(READ "${WORK}/plain.s" plain)
  file(READ "${WORK}/main.s" out)
  expect("${want}")

  if(plain MATCHES "${want}")
    message(FATAL_ERROR "`${want}` is there without ${ARGN}")
  endif()
endfunction()

changes(main.me "endbr64" -s guard=branch)
changes(main.me "%rsp, %rbp" -s frame=all)
changes(main.me "cfi_def_cfa" -s unwind=async)
changes(main.me "__stack_chk_fail" -s canary=all)
changes(main.me "p2align\t6" -s align=64)
changes(sum.me "ymm" -a x86-64-v3 -s vector=256)
changes(sum.me "zmm" -a x86-64-v4 -s vector=512)

# Without vectors, each number is added alone.
melo(. 0 build -b asm ${MAX} -x linux/x86_64 -p main.s -s vector=none sum.me)
file(READ "${WORK}/main.s" out)

if(out MATCHES "xmm")
  message(FATAL_ERROR "there are vectors:\n${out}")
endif()

# A library that nobody starts has no `main`.
if(out MATCHES "main:")
  message(FATAL_ERROR "there is a function `main`:\n${out}")
endif()

melo(. 0 build -b asm ${MAX} -x linux/aarch64 -p main.s -s guard=full main.me)
file(READ "${WORK}/main.s" out)
expect("hint\t#25" "hint\t#34")

# A product and a sum give the same digits everywhere, also where there are many units to join.
set(text "")
set(calls "")

foreach(i RANGE 1 60)
  string(APPEND text "#[inline(never)]\nfn line${i}(a: f64, b: f64) -> f64 {\n    a * b - 0.${i}\n}\n")
  string(APPEND calls "    println!(line${i}(0.${i}, 1.0 / 3.0));\n")
endforeach()

file(WRITE "${WORK}/digits.me" "${text}fn main() {\n${calls}}\n")
melo(. 0 run -o raw digits.me)
set(plain "${out}")

foreach(how IN ITEMS none thin full)
  melo(. 0 run ${MAX} -a native -l ${how} digits.me)

  if(NOT out STREQUAL plain)
    message(FATAL_ERROR "other digits with -l ${how}")
  endif()
endforeach()

# Products and sums are only joined if somebody asks for it.
foreach(how IN ITEMS no yes)
  melo(. 0 build -b asm ${MAX} -x linux/x86_64 -a x86-64-v3 -p main.s -s fuse=${how} fuse.me)
  file(READ "${WORK}/main.s" out)

  if(how STREQUAL yes)
    expect("vfmadd")
  elseif(out MATCHES "vfmadd")
    message(FATAL_ERROR "a product and a sum are one:\n${out}")
  endif()
endforeach()

# Programs still do the same.
set(flags "icf=safe" "icf=none" "gc=no" "strip=none" "llvm=-inline-threshold=500" "redzone=no"
          "frame=calls")

# The others are only for the linker of ELF, or name what is of Linux.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND flags "reloc=static" "guard=full" "bind=lazy" "id=sha1" "rpath=/opt/lib"
              "args=-z separate-code" "triple=x86_64-pc-linux-gnu" "canary=strong")
endif()

foreach(flag IN LISTS flags)
  melo(. 0 run ${MAX} -s ${flag} main.me)
  expect("88")
endforeach()

melo(. 0 run -l full -s vector=none -s llvm=-unroll-count=2 main.me)
expect("88")

# Mistakes.
function(refused want)
  melo(. 1 build ${MAX} ${ARGN} main.me)
  expect("${want}")
endfunction()

refused("has nothing for the setting `guard`" -b obj -x linux/riscv64 -s guard=full)
refused("is not one for x86_64" -b obj -x linux/x86_64 -s triple=aarch64-unknown-linux-gnu)
refused("have another size" -b obj -x linux/x86_64 -s triple=x86_64-pc-linux-gnux32)
refused("does not know these options" -s llvm=-nonsense)
refused("unknown argument" -s args=--nonsense)
refused("`icf` is one of: none safe all" -s icf=some)
melo(. 1 build ${MAX} -x none/wasm32 -b dyn -s rpath=/opt sum.me)
expect("no setting `rpath`")
