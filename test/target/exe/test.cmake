# Runs programs for those targets that this computer can run.
set(WASM none/wasm32)
set(WINDOWS windows/x86_64-gnu)
set(X86 linux/x86-gnu)
set(LINE "lime 0.30000000000000004")

find_program(NODE node)

if(NODE)
  set(script "WebAssembly.instantiate(require('fs').readFileSync('add.wasm'), {})\
.then(m => console.log(m.instance.exports.sum(1000)))")

  foreach(level raw max)
    melo(. 0 build -b dyn -o ${level} -x ${WASM} -p add.wasm add.me)
    execute_process(COMMAND "${NODE}" -e "${script}" WORKING_DIRECTORY "${WORK}"
                    OUTPUT_VARIABLE out TIMEOUT 60)
    expect("499500")
  endforeach()

  message("ok ${WASM}")
endif()

# Runs a program of main.me that ends with 7 and writes a line.
function(runs target)
  execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${WORK}"
                  RESULT_VARIABLE code OUTPUT_VARIABLE out TIMEOUT 100)

  if(NOT code STREQUAL 7)
    message(FATAL_ERROR "${target}: ${code}\n${out}")
  endif()

  expect("${LINE}")
  message("ok ${target}")
endfunction()

find_program(WINE wine)

if(WINE AND EXISTS /usr/x86_64-w64-mingw32)
  melo(. 0 build -x ${WINDOWS} -p main.exe main.me)
  set(ENV{WINEDEBUG} -all)
  runs(${WINDOWS} "${WINE}" main.exe)
endif()

if(EXISTS /usr/lib32/libc.so.6)
  runs(${X86} "${MELO}" run -x ${X86} main.me)
endif()
