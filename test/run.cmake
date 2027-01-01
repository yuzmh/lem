# run.cmake - Runs one test in an empty folder.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   cmake -DMELO=<melo> -DWORK=<folder> -DKIND=<kind> -DFILE=<path> -P run.cmake
#
# EMULATOR runs `melo` if it is built for another system, and PYTHON is for the
# tests that need it.
#
# KIND is one of:
#   run    compile FILE, and run its functions with #[test]
#   check  only look for errors in FILE
#   max    the same, optimized
#   bad    check that the errors of FILE are where they belong
#   doc    compile the examples of a page, and run their tests
#   std    check a copy of a cask, and run its tests, optimized and not
#   self   the same for the compiler itself
#   proof  let AUDIT, the checker of proof/, look at all programs in FILE
#   cask   copy the folder FILE, and follow its test.cmake

cmake_minimum_required(VERSION 3.25)

get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}" DIRECTORY)

if(CMAKE_HOST_WIN32)
  set(NOTHING NUL)
else()
  set(NOTHING /dev/null)
endif()

# What `melo` calls its flags and the folders that it writes.
set(MAX -o max)
set(OUT out)
set(KEPT ${OUT}/.cache)

if(NOT DEFINED ENV{ASAN_OPTIONS})
  set(ENV{ASAN_OPTIONS} detect_leaks=0:use_sigaltstack=0)
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# Its address for Git.  On Windows, a path begins with a letter.
string(REGEX REPLACE "^/" "" URL "${WORK}")
set(URL "file:///${URL}")

# melo(<folder> <status> <args>...) runs melo in <folder> of WORK. It has to end
# with <status>, and what it writes is in `out`.
function(melo folder status)
  execute_process(COMMAND ${EMULATOR} "${MELO}" ${ARGN}
                  WORKING_DIRECTORY "${WORK}/${folder}" INPUT_FILE ${NOTHING}
                  RESULT_VARIABLE code OUTPUT_VARIABLE out ERROR_VARIABLE out
                  TIMEOUT 100)

  if(NOT code STREQUAL status)
    message(FATAL_ERROR "melo ${ARGN}: ${code}, not ${status}\n${out}")
  endif()

  set(out "${out}" PARENT_SCOPE)
endfunction()

# expect(<text>...) looks for each text in `out`.
function(expect)
  foreach(text ${ARGN})
    string(FIND "${out}" "${text}" at)

    if(at EQUAL -1)
      message(FATAL_ERROR "missing `${text}` in:\n${out}")
    endif()
  endforeach()
endfunction()

# Makes a list of the lines of a text, in which `;` and brackets would split.
function(lines name text)
  string(REGEX REPLACE "[][;]" "." text "${text}")
  string(REPLACE "\n" ";" text "${text}")
  set(${name} "${text}" PARENT_SCOPE)
endfunction()

# In FILE, a comment `//! text` stands behind each line with an error, and the
# error has this text. There must be no other errors.
function(bad)
  execute_process(COMMAND ${EMULATOR} "${MELO}" check "${FILE}"
                  WORKING_DIRECTORY "${WORK}"
                  RESULT_VARIABLE code ERROR_VARIABLE errors TIMEOUT 100)
  file(READ "${FILE}" source)
  lines(source "${source}")
  lines(found "${errors}")
  set(number 0)
  set(wanted)

  # `foreach` skips empty lines, so take them one by one.
  list(LENGTH source count)

  while(number LESS count)
    list(GET source ${number} line)
    math(EXPR number "${number} + 1")

    if(line MATCHES "//! (.*)")
      set(want_${number} "${CMAKE_MATCH_1}")
      list(APPEND wanted ${number})
    endif()
  endwhile()

  # Of several errors on a line, the last one counts.
  set(seen)

  foreach(line IN LISTS found)
    if(line MATCHES ":([0-9]+):[0-9]+: error: (.*)")
      set(have_${CMAKE_MATCH_1} "${CMAKE_MATCH_2}")
      list(APPEND seen ${CMAKE_MATCH_1})
    endif()
  endforeach()

  set(all ${wanted} ${seen})
  list(REMOVE_DUPLICATES all)
  set(wrong "")

  foreach(at IN LISTS all)
    if(NOT DEFINED have_${at})
      string(APPEND wrong "${at}: missing: ${want_${at}}\n")
    elseif(NOT DEFINED want_${at})
      string(APPEND wrong "${at}: not expected: ${have_${at}}\n")
    else()
      string(FIND "${have_${at}}" "${want_${at}}" where)

      if(where EQUAL -1)
        string(APPEND wrong "${at}: wrong text: ${have_${at}}\n")
      endif()
    endif()
  endforeach()

  if(wrong OR NOT code STREQUAL 1 OR NOT wanted)
    message(FATAL_ERROR "${FILE} (${code}):\n${wrong}${errors}")
  endif()
endfunction()

# Each example is a program, or has tests, or both.
function(doc)
  file(READ "${FILE}" page)
  set(number 0)

  while(TRUE)
    string(FIND "${page}" "```rust\n" at)

    if(at EQUAL -1)
      break()
    endif()

    math(EXPR at "${at} + 8")
    string(SUBSTRING "${page}" ${at} -1 page)
    string(FIND "${page}" "```" end)
    string(SUBSTRING "${page}" 0 ${end} code)
    math(EXPR number "${number} + 1")
    file(WRITE "${WORK}/${number}/example${number}.me" "${code}")

    if(code MATCHES "#\\[test")
      set(how test)
    elseif(code MATCHES "#\\[bench")
      set(how bench)
    else()
      set(how run)
    endif()

    melo(${number} 0 ${how} example${number}.me)
  endwhile()
endfunction()

# Copies the folder FILE to WORK, without what `melo` wrote there.
function(copy)
  file(COPY "${FILE}/" DESTINATION "${WORK}"
       PATTERN ${OUT} EXCLUDE)
endfunction()

if(KIND STREQUAL "run")
  melo(. 0 test "${FILE}")
elseif(KIND STREQUAL "check")
  melo(. 0 check "${FILE}")
elseif(KIND STREQUAL "max")
  melo(. 0 test "${FILE}" ${MAX})
elseif(KIND STREQUAL "bad")
  bad()
elseif(KIND STREQUAL "doc")
  doc()
elseif(KIND STREQUAL "std" OR KIND STREQUAL "self")
  if(KIND STREQUAL "self")
    # Only its cask, as there is much more beside it.
    file(GLOB tests "${FILE}/test/*.me")
    file(COPY "${FILE}/cask.melo" "${FILE}/src" DESTINATION "${WORK}")
    file(COPY "${FILE}/llvm/ids.h" DESTINATION "${WORK}/llvm")
    file(COPY ${tests} DESTINATION "${WORK}/test")
    file(COPY "${FILE}/std/core" DESTINATION "${WORK}/std")
  else()
    copy()
  endif()

  melo(. 0 check -w)
  melo(. 0 test)
  melo(. 0 test ${MAX})
elseif(KIND STREQUAL "proof")
  file(GLOB programs "${FILE}/*.me")
  # This one is only right with `melo test`.
  list(FILTER programs EXCLUDE REGEX "/when.me$")

  foreach(program ${programs})
    get_filename_component(name "${program}" NAME_WE)
    melo(. 0 check -p "${name}.txt" "${program}")
  endforeach()

  file(GLOB texts "${WORK}/*.txt")
  execute_process(COMMAND "${AUDIT}" ${texts} RESULT_VARIABLE code
                  OUTPUT_VARIABLE out ERROR_VARIABLE out)
  message("${out}")

  if(NOT code EQUAL 0)
    message(FATAL_ERROR "the proven checker does not accept all of them")
  endif()
elseif(KIND STREQUAL "cask")
  copy()
  include("${WORK}/test.cmake")
else()
  message(FATAL_ERROR "no kind of test: ${KIND}")
endif()
