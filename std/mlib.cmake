# mlib.cmake - Prepares the standard casks for each profile, in the folder TO.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   cmake -DMELO=<melo> -DTO=<folder> -P mlib.cmake
#
# MELO looks for them beside `std`.  Without them it makes its own, once for
# each cask.

set(work "${TO}.work")
file(REMOVE_RECURSE "${TO}" "${work}")
file(MAKE_DIRECTORY "${TO}" "${work}")
file(WRITE "${work}/none.me" "fn main() {}\n")

foreach(level raw dev min max)
  execute_process(COMMAND "${MELO}" build -o ${level} -b mir none.me
                  WORKING_DIRECTORY "${work}" RESULT_VARIABLE code
                  OUTPUT_VARIABLE out ERROR_VARIABLE out)

  if(NOT code EQUAL 0)
    message(WARNING "the standard casks are not prepared for ${level}:\n${out}")
  endif()
endforeach()

file(GLOB files "${work}/out/.cache/lib/*.mlib")
file(COPY ${files} DESTINATION "${TO}")
file(REMOVE_RECURSE "${work}")
