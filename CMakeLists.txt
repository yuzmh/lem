# CMakeLists.txt - Build, test and install LEM.
#
# Part of the LEM project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   cmake --workflow --preset release    configure, build and test
#   cmake --build build -t format        the layout of the C code
#   cmake --build build -t bench         measurements against clang and rustc
#   cmake --build build -t fast          a faster compiler, in build/fast

cmake_minimum_required(VERSION 3.25)
project(Lem VERSION 0.1.0 LANGUAGES C CXX
        DESCRIPTION "The compiler of the language LEM")

set(LEM_LLVM_VERSION 23)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(LEM_SANITIZE "Check the memory of the compiler" OFF)
set(LEM_PROFILE "" CACHE STRING "`make` or `use` what is known of its runs")
set(LEM_STD "" CACHE STRING "The repository with the standard casks")

include(GNUInstallDirs)

find_package(LLVM REQUIRED CONFIG HINTS /usr/lib/llvm-${LEM_LLVM_VERSION} /usr)

if(NOT LLVM_VERSION_MAJOR EQUAL LEM_LLVM_VERSION)
  message(FATAL_ERROR "LEM needs LLVM ${LEM_LLVM_VERSION}, and ${LLVM_DIR} has "
                      "${LLVM_PACKAGE_VERSION}; set LLVM_DIR")
endif()

find_library(LEM_LIBLLVM NAMES LLVM LLVM-${LEM_LLVM_VERSION}
             PATHS ${LLVM_LIBRARY_DIRS} NO_DEFAULT_PATH REQUIRED)

# LLD has a library for each format of object files.
foreach(part ELF MinGW COFF MachO Wasm Common)
  find_library(LEM_LLD_${part} lld${part} PATHS ${LLVM_LIBRARY_DIRS} REQUIRED)
  list(APPEND LEM_LLD ${LEM_LLD_${part}})
endforeach()

find_path(LEM_Z3_INCLUDE z3.h REQUIRED)
find_library(LEM_Z3 z3 REQUIRED)
find_program(LEM_RE2C re2c REQUIRED)
file(REAL_PATH "${LEM_LIBLLVM}" LEM_LLVM_FILE)
message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION}")

add_compile_options(-Wall -Wextra)

# The cache knows a compiler by this number, which the linker makes of its bytes.
add_link_options(-Wl,--build-id=sha1)

if(LEM_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_custom_command(
  OUTPUT lex.c
  COMMAND ${LEM_RE2C} -W -b "${PROJECT_SOURCE_DIR}/src/front/lex.re"
          -o "${CMAKE_CURRENT_BINARY_DIR}/lex.c"
  DEPENDS src/front/lex.re VERBATIM)

# The compiler.  LLVM and Z3 are only loaded when they are needed.
file(GLOB LEM_SOURCES CONFIGURE_DEPENDS src/*/*.c)
add_executable(lem ${LEM_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/lex.c")
target_include_directories(lem PRIVATE src ${LEM_Z3_INCLUDE})
target_compile_definitions(lem PRIVATE _GNU_SOURCE
                           LEM_VERSION="${PROJECT_VERSION}"
                           LEM_LLVM="${LEM_LLVM_FILE}"
                           LEM_Z3="${LEM_Z3}" LEM_STD="${LEM_STD}")
target_link_libraries(lem PRIVATE m ${CMAKE_DL_LIBS})
set_target_properties(lem PROPERTIES ENABLE_EXPORTS ON
                      INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

# GCC orders the code by what runs of the compiler have shown.
if(LEM_PROFILE STREQUAL make)
  target_compile_options(lem PRIVATE -fprofile-generate -fprofile-update=atomic)
  target_link_options(lem PRIVATE -fprofile-generate)
elseif(LEM_PROFILE STREQUAL use)
  target_compile_options(lem PRIVATE -fprofile-use -fprofile-correction
                         -Wno-missing-profile)
endif()

add_custom_target(fast
  COMMAND ${CMAKE_COMMAND} -DFROM=${PROJECT_SOURCE_DIR}
          -DTO=${CMAKE_BINARY_DIR}/fast -DSTD=${LEM_STD}
          -P "${PROJECT_SOURCE_DIR}/test/fast.cmake" VERBATIM)

# The compiler looks for the standard casks beside it first.
file(CREATE_LINK "${PROJECT_SOURCE_DIR}/std" "${CMAKE_BINARY_DIR}/std" SYMBOLIC)

# What makes machine code.  It uses functions of the compiler.
file(GLOB LEM_EMIT CONFIGURE_DEPENDS src/emit/*.cc)
add_library(lemgen MODULE ${LEM_EMIT})
target_include_directories(lemgen PRIVATE src)
target_include_directories(lemgen SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_options(lemgen PRIVATE -fno-rtti -fno-exceptions
                       -Wno-unused-parameter)
target_link_libraries(lemgen PRIVATE lem ${LEM_LLD} ${LEM_LIBLLVM})

install(TARGETS lem RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# A file that an older version had would be a part of its cask.
install(CODE "file(REMOVE_RECURSE
  \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/lem/std\")")
# Running the tests of a cask leaves a cache and results in its folder.
install(DIRECTORY std DESTINATION ${CMAKE_INSTALL_DATADIR}/lem
        PATTERN .lem EXCLUDE
        PATTERN out EXCLUDE
        PATTERN test EXCLUDE)
install(TARGETS lemgen LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})

# The tests and the random programs of fuzz.py need Python, and so does `bench`.
find_package(Python REQUIRED COMPONENTS Interpreter)

enable_testing()
add_subdirectory(test)

# The layout of the C code.
find_program(LEM_CLANG_FORMAT NAMES clang-format
             HINTS "${LLVM_TOOLS_BINARY_DIR}")

if(LEM_CLANG_FORMAT)
  file(GLOB LEM_STYLED CONFIGURE_DEPENDS
       src/*.h src/*/*.h src/*/*.c src/*/*.cc bench/*.c)
  add_custom_target(format COMMAND "${LEM_CLANG_FORMAT}" -i ${LEM_STYLED}
                    VERBATIM)
  add_custom_target(check-format
    COMMAND "${LEM_CLANG_FORMAT}" --dry-run -Werror ${LEM_STYLED} VERBATIM)
endif()

add_custom_target(bench
  COMMAND Python::Interpreter "${PROJECT_SOURCE_DIR}/bench/run.py"
          $<TARGET_FILE:lem>
  DEPENDS lem lemgen USES_TERMINAL VERBATIM)
