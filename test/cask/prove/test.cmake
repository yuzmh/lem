# What is proven does not depend on the profile, nor on whether a program is
# made.
foreach(name flow match move op own)
  file(READ "${ROOT}/test/run/${name}.em" text)
  file(WRITE "${WORK}/${name}.em" "${text}\nfn main() {}\n")
  set(known)

  foreach(args "check" "build;-b;mir;-o;raw" "build;-b;mir;-o;dev"
                "build;-b;mir;-o;max")
    file(REMOVE_RECURSE "${WORK}/${OUT}")
    lem(. 0 ${args} -t ${name}.em)

    if(NOT out MATCHES "[0-9]+ checks: [^;]+")
      message(FATAL_ERROR "no checks in:\n${out}")
    endif()

    if(known AND NOT known STREQUAL CMAKE_MATCH_0)
      message(FATAL_ERROR "${args}: ${CMAKE_MATCH_0}, not ${known}")
    endif()

    set(known "${CMAKE_MATCH_0}")
  endforeach()
endforeach()
