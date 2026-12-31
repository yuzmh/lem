# What each setting changes, in the code and in the program.

# Compiles FILE to text, which has WANT, and does not have it without a setting.
function(changes file want)
  lem(. 0 build -b asm ${MAX} -x linux/x86_64 -p plain.s ${file})
  lem(. 0 build -b asm ${MAX} -x linux/x86_64 -p main.s ${ARGN} ${file})
  file(READ "${WORK}/plain.s" plain)
  file(READ "${WORK}/main.s" out)
  expect("${want}")

  if(plain MATCHES "${want}")
    message(FATAL_ERROR "`${want}` is there without ${ARGN}")
  endif()
endfunction()

changes(main.em "endbr64" -s guard=branch)
changes(main.em "%rsp, %rbp" -s frame=all)
changes(main.em "cfi_def_cfa" -s unwind=async)
changes(main.em "__stack_chk_fail" -s canary=all)
changes(main.em "p2align\t6" -s align=64)
changes(sum.em "ymm" -a x86-64-v3 -s vector=256)
changes(sum.em "zmm" -a x86-64-v4 -s vector=512)

# Without vectors, each number is added alone.
lem(. 0 build -b asm ${MAX} -x linux/x86_64 -p main.s -s vector=none sum.em)
file(READ "${WORK}/main.s" out)

if(out MATCHES "xmm")
  message(FATAL_ERROR "there are vectors:\n${out}")
endif()

# A library that nobody starts has no `main`.
if(out MATCHES "main:")
  message(FATAL_ERROR "there is a function `main`:\n${out}")
endif()

lem(. 0 build -b asm ${MAX} -x linux/aarch64 -p main.s -s guard=full main.em)
file(READ "${WORK}/main.s" out)
expect("hint\t#25" "hint\t#34")

# Programs still do the same.
set(flags "icf=safe" "icf=none" "gc=no" "strip=none" "llvm=-inline-threshold=500" "redzone=no"
          "frame=calls")

# The others are only for the linker of ELF, or name what is of Linux.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
  list(APPEND flags "reloc=static" "guard=full" "bind=lazy" "id=sha1" "rpath=/opt/lib"
              "args=-z separate-code" "triple=x86_64-pc-linux-gnu" "canary=strong")
endif()

foreach(flag IN LISTS flags)
  lem(. 0 run ${MAX} -s ${flag} main.em)
  expect("88")
endforeach()

lem(. 0 run -l full -s vector=none -s llvm=-unroll-count=2 main.em)
expect("88")

# Mistakes.
function(refused want)
  lem(. 1 build ${MAX} ${ARGN} main.em)
  expect("${want}")
endfunction()

refused("has nothing for the setting `guard`" -b obj -x linux/riscv64 -s guard=full)
refused("is not one for x86_64" -b obj -x linux/x86_64 -s triple=aarch64-unknown-linux-gnu)
refused("have another size" -b obj -x linux/x86_64 -s triple=x86_64-pc-linux-gnux32)
refused("does not know these options" -s llvm=-nonsense)
refused("unknown argument" -s args=--nonsense)
refused("`icf` is one of: none safe all" -s icf=some)
lem(. 1 build ${MAX} -x none/wasm32 -b dyn -s rpath=/opt sum.em)
expect("no setting `rpath`")
