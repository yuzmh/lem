# CMakeLists.txt - The tests.
#
# Part of the LEM project, under the MIT License.
# SPDX-License-Identifier: MIT

find_package(Python COMPONENTS Interpreter REQUIRED)

function(lem_test name)
  add_test(NAME ${name} COMMAND Python::Interpreter ${ARGN})
  set_tests_properties(${name} PROPERTIES TIMEOUT 200)
endfunction()

set(CHECK "${CMAKE_CURRENT_SOURCE_DIR}/check.py" $<TARGET_FILE:lem>)
file(GLOB RUN CONFIGURE_DEPENDS run/*.em)
file(GLOB BAD CONFIGURE_DEPENDS bad/*.em)

foreach(file ${RUN})
  cmake_path(GET file STEM name)
  lem_test(run.${name} ${CHECK} run "${file}")
  lem_test(fast.${name} ${CHECK} fast "${file}")
endforeach()

foreach(file ${BAD})
  cmake_path(GET file STEM name)
  lem_test(bad.${name} ${CHECK} bad "${file}")
endforeach()

file(GLOB_RECURSE PAGES CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/doc/*.md")

foreach(file "${PROJECT_SOURCE_DIR}/README.md" ${PAGES})
  file(READ "${file}" text)

  if(text MATCHES "```rust")
    file(RELATIVE_PATH name "${PROJECT_SOURCE_DIR}" "${file}")
    lem_test(${name} ${CHECK} doc "${file}")
  endif()
endforeach()

# Each case of project.py.
file(STRINGS project.py lines REGEX "^def [a-z]+\\(\\):")

foreach(line ${lines})
  string(REGEX REPLACE "def ([a-z]+).*" "\\1" name "${line}")
  lem_test(project.${name} "${CMAKE_CURRENT_SOURCE_DIR}/project.py" $<TARGET_FILE:lem> ${name})
endforeach()

foreach(name objects programs)
  lem_test(target.${name} "${CMAKE_CURRENT_SOURCE_DIR}/target.py" $<TARGET_FILE:lem> ${name})
endforeach()

# The standard casks.
foreach(name core alloc)
  lem_test(std.${name} ${CHECK} cask "${PROJECT_SOURCE_DIR}/std/${name}")
endforeach()

# A few programs made at random; fuzz.py says how to run more.
set(FUZZ "${CMAKE_CURRENT_SOURCE_DIR}/fuzz.py" $<TARGET_FILE:lem>)

foreach(seed 1 2 3 4)
  lem_test(fuzz.compare${seed} ${FUZZ} compare 50 ${seed})
endforeach()

lem_test(fuzz.break ${FUZZ} break 10)
set_tests_properties(fuzz.break PROPERTIES RUN_SERIAL ON)
