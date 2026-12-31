# A program without `core` has what the compiler needs itself. It ends with 100
# and the length of the text of its panic.
melo(. 139 run)

if(out MATCHES "warning")
  message(FATAL_ERROR "${out}")
endif()

file(COPY "${WORK}/more.me" DESTINATION "${WORK}/src")
melo(. 1 check)
expect("nothing is there for `<=>`")
