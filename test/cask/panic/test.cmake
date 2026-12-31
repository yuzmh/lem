# A program says what a failed check does.
foreach(level raw dev min max)
  # stops(<text> <flags>...) builds the program and looks at how it ends.
  function(stops text)
    lem(. 0 build -o ${level} ${ARGN})
    execute_process(COMMAND "${WORK}/${OUT}/${level}/panic" RESULT_VARIABLE code
                    OUTPUT_QUIET ERROR_VARIABLE out)

    if(NOT code MATCHES "abort|Abort|134")
      message(FATAL_ERROR "the program ended with ${code}")
    endif()

    if(NOT out STREQUAL "mine: ${text}\n")
      message(FATAL_ERROR "${level} wrote:\n${out}")
    endif()
  endfunction()

  stops("src/main.em:14:8: this index is out of bounds")
  stops("src/main.em:13:5: seven is not good" -d seven=yes)
  stops("src/main.em:14:8: this index is out of bounds" -d twice=yes)
endforeach()
