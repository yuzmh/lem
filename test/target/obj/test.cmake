# Makes an object file for each target that `melo` knows.
melo(. 0 build -x list)
string(REGEX MATCHALL "[a-z0-9]+/[a-z0-9_-]+" targets "${out}")
list(LENGTH targets count)

if(count LESS 200)
  message(FATAL_ERROR "only ${count} targets:\n${out}")
endif()

set(done 0)

# What stands in one call runs at the same time.
while(targets)
  list(SUBLIST targets 0 6 some)
  list(REMOVE_ITEM targets ${some})
  set(commands)

  foreach(target ${some})
    string(MAKE_C_IDENTIFIER "${target}" file)
    list(APPEND commands COMMAND "${MELO}" build -b obj ${MAX} -q -x ${target} -p ${file} sum.me)
  endforeach()

  execute_process(${commands} WORKING_DIRECTORY "${WORK}" RESULTS_VARIABLE codes
                  ERROR_VARIABLE errors TIMEOUT 100)

  # LLVM can be built without some processors, and has one only as text.
  string(REGEX MATCHALL "LLVM (makes no|cannot make)" missing "${errors}")
  list(LENGTH missing missing)
  list(FILTER codes EXCLUDE REGEX "^0$")
  list(LENGTH codes failed)

  if(NOT failed EQUAL missing)
    message(FATAL_ERROR "${some}:\n${errors}")
  endif()

  list(LENGTH some n)
  math(EXPR done "${done} + ${n} - ${failed}")
endwhile()

message("object files for ${done} of ${count} targets")
