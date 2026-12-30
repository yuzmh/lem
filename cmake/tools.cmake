# tools.cmake - Style and measurements.
#
# Part of the LEM project, under the MIT License.
# SPDX-License-Identifier: MIT

find_program(LEM_CLANG_FORMAT NAMES clang-format
             HINTS "${LLVM_TOOLS_BINARY_DIR}")

file(GLOB LEM_STYLED CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/src/*.h" "${PROJECT_SOURCE_DIR}/src/*/*.h"
  "${PROJECT_SOURCE_DIR}/src/*/*.c" "${PROJECT_SOURCE_DIR}/src/*/*.cc"
  "${PROJECT_SOURCE_DIR}/bench/*.c")

if(LEM_CLANG_FORMAT)
  add_custom_target(format COMMAND "${LEM_CLANG_FORMAT}" -i ${LEM_STYLED}
                    VERBATIM)
  add_custom_target(check-format
    COMMAND "${LEM_CLANG_FORMAT}" --dry-run -Werror ${LEM_STYLED} VERBATIM)
endif()

add_custom_target(bench
  COMMAND Python::Interpreter "${PROJECT_SOURCE_DIR}/bench/compare.py"
          $<TARGET_FILE:lem>
  DEPENDS lem lemgen USES_TERMINAL VERBATIM)

# What the passes and the generator of code of LLVM cost.
add_executable(benchllvm EXCLUDE_FROM_ALL "${PROJECT_SOURCE_DIR}/bench/llvm.c")
target_include_directories(benchllvm SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_link_libraries(benchllvm PRIVATE ${LEM_LIBLLVM})
