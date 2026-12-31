# stamp.cmake - Writes a number of the sources to OUT.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   cmake -DOUT=<header> -DMADE=<text> -P stamp.cmake -- <files>...
#
# The number changes with a file or with TEXT, and is the same on each computer.

set(all "${MADE}")
set(isfile OFF)

foreach(i RANGE ${CMAKE_ARGC})
  if(isfile AND DEFINED CMAKE_ARGV${i})
    file(SHA1 "${CMAKE_ARGV${i}}" sum)
    string(APPEND all " ${sum}")
  elseif("${CMAKE_ARGV${i}}" STREQUAL "--")
    set(isfile ON)
  endif()
endforeach()

string(SHA1 sum "${all}")
file(WRITE "${OUT}" "#define MELO_STAMP \"${sum}\"\n")
