# Symbols have only letters, digits and `_`, and `lem -d` reads them.
function(names file)
  execute_process(COMMAND "${LEM}" -d INPUT_FILE "${WORK}/${file}"
                  OUTPUT_VARIABLE out COMMAND_ERROR_IS_FATAL ANY)
  set(out "${out}" PARENT_SCOPE)
endfunction()

lem(. 0 run main.em)
lem(. 0 build -b asm -o raw -x linux/x86_64 -p a.s main.em)
file(READ "${WORK}/a.s" text)

if(NOT text MATCHES "_L5twice:" OR text MATCHES "\"[^\"\n]*\":")
  message(FATAL_ERROR "a symbol is not short:\n${text}")
endif()

names(a.s)
expect("twice:" "places of twice" "static inner::LIMIT"
       "inner::Pair<core::option::Option<u32>, 2>::first<main{0}>:")

# One name, and what is no symbol of LEM.
file(WRITE "${WORK}/one"
     "at _L4core4sort5quickIm_SmEB51KV0EE+0x4, _LXq _L9ab main _L_x5panic\n")
names(one)
expect("at core::sort::quick<u32, [u32]::sort{0}>+0x4, _LXq _L9ab main lem panic")
