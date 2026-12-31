# Symbols have only letters, digits and `_`, and `melo -d` reads them.
function(names file)
  execute_process(COMMAND "${MELO}" -d INPUT_FILE "${WORK}/${file}"
                  OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
  set(out "${out}" PARENT_SCOPE)
endfunction()

melo(. 0 run main.me)
melo(. 0 build -b asm -o raw -x linux/x86_64 -p a.s main.me)
file(READ "${WORK}/a.s" text)

if(NOT text MATCHES "_M5twice:" OR text MATCHES "\"[^\"\n]*\":")
  message(FATAL_ERROR "a symbol is not short:\n${text}")
endif()

names(a.s)
expect("twice:" "places of twice" "static inner::LIMIT"
       "inner::Pair<core::option::Option<u32>, 2>::first<main{0}>:")

# One name, and what is no symbol of Melo.
file(WRITE "${WORK}/one"
     "at _M4core4sort5quickIm_SmEB51KV0EE+0x4, _MXq _M9ab main _M_x5panic\n")
names(one)
expect("at core::sort::quick<u32, [u32]::sort{0}>+0x4, _MXq _M9ab main melo panic")

# What stands for the output is written to, and not replaced.
if(NOT WIN32)
  execute_process(COMMAND "${MELO}" build -b asm -o raw -p /dev/stdout main.me
                  COMMAND "${MELO}" -d WORKING_DIRECTORY "${WORK}"
                  OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
  expect("twice:")
endif()
