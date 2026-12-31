# A program says what a failed check does.
foreach(level raw dev min max)
  # stops(<text> <flags>...) builds the program and looks at how it ends.
  function(stops text)
    melo(. 0 build -o ${level} ${ARGN})
    execute_process(COMMAND "${WORK}/${OUT}/${level}/panic" RESULT_VARIABLE code
                    OUTPUT_VARIABLE before ERROR_VARIABLE out)

    # Windows has no signals, and `abort` ends with a number.
    if(NOT code MATCHES "abort|Abort|134|0xc0000409|^3$")
      message(FATAL_ERROR "the program ended with ${code}")
    endif()

    if(NOT out STREQUAL "mine: ${text}\n")
      message(FATAL_ERROR "${level} wrote:\n${out}")
    endif()

    # The library for C kept this until then.
    if(NOT before STREQUAL "before")
      message(FATAL_ERROR "${level} lost what it printed: ${before}")
    endif()
  endfunction()

  stops("src/main.me:14:8: this index is out of bounds")
  stops("src/main.me:13:5: seven is not good" -d seven=yes)
  stops("src/main.me:14:8: this index is out of bounds" -d twice=yes)
  stops("src/main.me:24:13: this call breaks a condition of the function" -d object=yes)
endforeach()
