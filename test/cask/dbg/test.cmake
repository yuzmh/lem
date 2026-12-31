# Debuggers get lines, variables and types.
melo(. 0 build -g -o raw)

set(program "${WORK}/${OUT}/raw/seen")
execute_process(COMMAND "${program}" ERROR_VARIABLE out OUTPUT_QUIET)
expect("main.me:7:")

# There is no `dprintf` there.
if(NOT WIN32)
  expect("the index is 5, and the length 2")
endif()

# On Windows, gdb does not find who called `abort`.
find_program(GDB gdb)

if(NOT GDB OR WIN32)
  return()
endif()

set(commands)

foreach(command "set debuginfod enabled off" run "up 4" "info locals" "info args")
  list(APPEND commands -ex "${command}")
endforeach()

execute_process(COMMAND "${GDB}" -batch ${commands} "${program}"
                OUTPUT_VARIABLE out ERROR_QUIET TIMEOUT 60)
expect("main.me:7" "first = 7" "w: 3, name: \"abc\"" "[7, 8]")
