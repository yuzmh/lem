# What the command line says of the processor and the program.

# Compiles main.me to text, which has to have WANT.
function(text want)
  melo(. 0 build -b asm ${MAX} -p main.s ${ARGN} main.me)
  file(READ "${WORK}/main.s" out)
  expect("${want}")
endfunction()

text("$24, %eax" -x linux/x86_64)
text("$42, %eax" -x linux/x86_64 -a x86-64-v2)
text("$42, %eax" -x linux/x86_64 -i sse4.2,popcnt)
text("$24, %eax" -x linux/x86_64 -a x86-64-v2 -u sse4.2)
text("$42, %eax" -x linux/x86_64 -s with=sse4.2)
text("muldf3" -x linux/x86_64 -s float=soft)

# A kernel, at the place that a script says.
melo(. 0 build -x none/x86_64 -s code=kernel -s reloc=static -s script=kernel.ld -s entry=thrice
    -p kernel main.me)
file(READ "${WORK}/kernel" head LIMIT 32 HEX)

if(NOT head MATCHES "[0-9a-f][0-9a-f]00200000000000$")
  message(FATAL_ERROR "the kernel is not where it belongs: ${head}")
endif()

# Results of other targets have a folder of their own.
melo(. 0 build -b obj ${MAX} -x none/x86_64 main.me)

if(NOT EXISTS "${WORK}/${OUT}/max/none-x86_64/main.o")
  message(FATAL_ERROR "there is no object file")
endif()

melo(. 1 build -x linux/x86_64 -a nothing main.me)
expect("there is no processor `nothing` for x86_64" "-x linux/x86_64")
melo(. 1 build -x linux/x86_64 -i nothing main.me)
expect("there is no feature `nothing` for x86_64")
melo(. 1 build -s code=far main.me)
expect("`code` is one of: tiny small kernel medium large")
melo(. 1 build -x x86_64-linux-gnu main.me)
expect("there is no target `x86_64-linux-gnu`" "os/arch-abi")

melo(. 0 build -x none/thumb -a list)
expect("cortex-m4")
melo(. 0 build -x linux/x86_64 -i list -a x86-64-v3)
expect("avx2                             * ")
