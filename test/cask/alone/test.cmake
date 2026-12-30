# A program without `core` has what the compiler needs itself. It ends with 100
# and the length of the text of its panic.
lem(. 139 run)

if(out MATCHES "warning")
  message(FATAL_ERROR "${out}")
endif()

file(COPY "${WORK}/more.em" DESTINATION "${WORK}/src")
lem(. 1 check)
expect("nothing is there for `<=>`")
