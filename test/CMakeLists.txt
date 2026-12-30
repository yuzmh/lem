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

lem_test(doc.language ${CHECK} doc "${PROJECT_SOURCE_DIR}/doc/language.md")
lem_test(doc.readme ${CHECK} doc "${PROJECT_SOURCE_DIR}/README.md")
lem_test(project "${CMAKE_CURRENT_SOURCE_DIR}/project.py" $<TARGET_FILE:lem>)

# A few programs made at random; fuzz.py says how to run more.
set(FUZZ "${CMAKE_CURRENT_SOURCE_DIR}/fuzz.py" $<TARGET_FILE:lem>)
lem_test(fuzz.compare ${FUZZ} compare 200)
lem_test(fuzz.break ${FUZZ} break 10)
set_tests_properties(fuzz.break PROPERTIES RUN_SERIAL ON)
