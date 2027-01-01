# CMakeLists.txt - The tests.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT

# Each test has a folder of its own, which run.cmake empties first.  In `out`, no
# workspace is around it.
cmake_path(GET CMAKE_BINARY_DIR FILENAME melo_build)
function(melo_test name kind file)
  add_test(NAME ${name}
           COMMAND ${CMAKE_COMMAND} -DMELO=$<TARGET_FILE:melo> -DKIND=${kind}
                   "-DFILE=${file}"
                   "-DEMULATOR=${CMAKE_CROSSCOMPILING_EMULATOR}"
                   "-DPYTHON=${Python_EXECUTABLE}"
                   "-DAUDIT=${PROJECT_SOURCE_DIR}/proof/.lake/build/bin/audit"
                   "-DWORK=${PROJECT_SOURCE_DIR}/out/test/${melo_build}/${name}"
                   -P "${CMAKE_CURRENT_SOURCE_DIR}/run.cmake")
  set_tests_properties(${name} PROPERTIES TIMEOUT 200)
endfunction()

file(GLOB RUN CONFIGURE_DEPENDS run/*.me)
file(GLOB BAD CONFIGURE_DEPENDS bad/*.me)

# Without what makes machine code, the errors are left, and what runs in the
# compiler.  `attr` asks LLVM for features, and `when` needs `melo test`.
if(NOT MELO_EMIT)
  list(FILTER RUN EXCLUDE REGEX "/(attr|when)\\.me$")

  foreach(file ${RUN})
    cmake_path(GET file STEM name)
    melo_test(check.${name} check "${file}")
  endforeach()

  foreach(file ${BAD})
    cmake_path(GET file STEM name)
    melo_test(bad.${name} bad "${file}")
  endforeach()

  return()
endif()

foreach(file ${RUN})
  cmake_path(GET file STEM name)
  melo_test(run.${name} run "${file}")
  melo_test(max.${name} max "${file}")
endforeach()

foreach(file ${BAD})
  cmake_path(GET file STEM name)
  melo_test(bad.${name} bad "${file}")
endforeach()

file(GLOB_RECURSE PAGES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/doc/*.md")

foreach(file "${PROJECT_SOURCE_DIR}/README.md" ${PAGES})
  file(READ "${file}" text)

  if(text MATCHES "```rust")
    file(RELATIVE_PATH name "${PROJECT_SOURCE_DIR}" "${file}")
    melo_test(${name} doc "${file}")
  endif()
endforeach()

# Whole casks, and the programs for other processors.
foreach(kind cask target)
  file(GLOB folders CONFIGURE_DEPENDS ${kind}/*)

  foreach(folder ${folders})
    cmake_path(GET folder FILENAME name)

    # Only the compiler in Melo knows `build.me`.
    if(name STREQUAL "build")
      continue()
    endif()

    melo_test(${kind}.${name} cask "${folder}")
  endforeach()
endforeach()

# The standard casks.
file(GLOB folders CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/std/*/cask.melo")

foreach(file ${folders})
  cmake_path(GET file PARENT_PATH folder)
  cmake_path(GET folder FILENAME name)
  melo_test(std.${name} std "${folder}")
endforeach()

# The compiler in Melo.
melo_test(self self "${PROJECT_SOURCE_DIR}")

# A few programs made at random; fuzz.py says how to run more.
function(melo_fuzz name)
  add_test(NAME fuzz.${name}
           COMMAND Python::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/fuzz.py"
                   $<TARGET_FILE:melo> ${ARGN})
  set_tests_properties(fuzz.${name} PROPERTIES TIMEOUT 200)
endfunction()

foreach(seed 1 2 3 4)
  melo_fuzz(compare${seed} compare 50 ${seed})
endforeach()

melo_fuzz(break break 10)
set_tests_properties(fuzz.break PROPERTIES RUN_SERIAL ON
                     ENVIRONMENT ASAN_OPTIONS=detect_leaks=0:use_sigaltstack=0)

# The proof of the rules for borrows, and what the compiler claims, if Lean is
# there.
find_program(MELO_LAKE lake)

if(MELO_LAKE)
  set(proof "${PROJECT_SOURCE_DIR}/proof")
  set(audit "${proof}/.lake/build/bin/audit")

  add_test(NAME proof.rules COMMAND "${MELO_LAKE}" build
           WORKING_DIRECTORY "${proof}")
  add_test(NAME proof.wrong COMMAND "${audit}" "${proof}/test/wrong.txt")
  melo_test(proof.right proof "${CMAKE_CURRENT_SOURCE_DIR}/run")

  set_tests_properties(proof.rules PROPERTIES FIXTURES_SETUP proof TIMEOUT 600)
  set_tests_properties(proof.wrong proof.right PROPERTIES FIXTURES_REQUIRED proof)
  set_tests_properties(proof.wrong PROPERTIES
                       PASS_REGULAR_EXPRESSION "\n0 right, 12 wrong")
endif()
