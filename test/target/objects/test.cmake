# Makes an object file for each target that `lem` knows.
lem(. 0 targets)
string(REGEX MATCHALL "\n *[^ \n]+-[^ \n]+" targets "\n${out}")
list(LENGTH targets count)

if(count LESS 90)
  message(FATAL_ERROR "only ${count} targets:\n${out}")
endif()

foreach(target ${targets})
  string(STRIP "${target}" target)
  string(MAKE_C_IDENTIFIER "${target}" file)
  lem(. 0 build -b:obj ${FAST} -x ${target} -p ${file} sum.em)
endforeach()

message("${count} targets")
