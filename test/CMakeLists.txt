# CMakeLists.txt - The tests.
#
# Part of the LEM project, under the MIT License.
# SPDX-License-Identifier: MIT

# Each test has a folder of its own, which run.cmake empties first.
function(lem_test name kind file)
  add_test(NAME ${name}
           COMMAND ${CMAKE_COMMAND} -DLEM=$<TARGET_FILE:lem> -DKIND=${kind}
                   "-DFILE=${file}"
                   "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/work/${name}"
                   -P "${CMAKE_CURRENT_SOURCE_DIR}/run.cmake")
  set_tests_properties(${name} PROPERTIES TIMEOUT 200)
endfunction()

file(GLOB RUN CONFIGURE_DEPENDS run/*.em)
file(GLOB BAD CONFIGURE_DEPENDS bad/*.em)

foreach(file ${RUN})
  cmake_path(GET file STEM name)
  lem_test(run.${name} run "${file}")
  lem_test(max.${name} max "${file}")
endforeach()

foreach(file ${BAD})
  cmake_path(GET file STEM name)
  lem_test(bad.${name} bad "${file}")
endforeach()

file(GLOB_RECURSE PAGES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/doc/*.md")

foreach(file "${PROJECT_SOURCE_DIR}/README.md" ${PAGES})
  file(READ "${file}" text)

  if(text MATCHES "```rust")
    file(RELATIVE_PATH name "${PROJECT_SOURCE_DIR}" "${file}")
    lem_test(${name} doc "${file}")
  endif()
endforeach()

# Whole casks, and the programs for other processors.
foreach(kind cask target)
  file(GLOB folders CONFIGURE_DEPENDS ${kind}/*)

  foreach(folder ${folders})
    cmake_path(GET folder FILENAME name)
    lem_test(${kind}.${name} cask "${folder}")
  endforeach()
endforeach()

# The standard casks.
foreach(name core alloc std)
  lem_test(std.${name} std "${PROJECT_SOURCE_DIR}/std/${name}")
endforeach()

# A few programs made at random; fuzz.py says how to run more.
function(lem_fuzz name)
  add_test(NAME fuzz.${name}
           COMMAND Python::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/fuzz.py"
                   $<TARGET_FILE:lem> ${ARGN})
  set_tests_properties(fuzz.${name} PROPERTIES TIMEOUT 200)
endfunction()

foreach(seed 1 2 3 4)
  lem_fuzz(compare${seed} compare 50 ${seed})
endforeach()

lem_fuzz(break break 10)
set_tests_properties(fuzz.break PROPERTIES RUN_SERIAL ON
                     ENVIRONMENT ASAN_OPTIONS=detect_leaks=0:use_sigaltstack=0)
