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
# Without it there is no LLVM to find, and `lem` only checks programs.
option(LEM_EMIT "Build what makes machine code" ON)

include(GNUInstallDirs)

if(LEM_EMIT)
  find_package(LLVM REQUIRED CONFIG
               HINTS /usr/lib/llvm-${LEM_LLVM_VERSION} /usr)

  if(NOT LLVM_VERSION_MAJOR EQUAL LEM_LLVM_VERSION)
    message(FATAL_ERROR "LEM needs LLVM ${LEM_LLVM_VERSION}, and ${LLVM_DIR} "
                        "has ${LLVM_PACKAGE_VERSION}; set LLVM_DIR")
  endif()

  find_library(LEM_LIBLLVM NAMES LLVM LLVM-${LEM_LLVM_VERSION}
               PATHS ${LLVM_LIBRARY_DIRS} NO_DEFAULT_PATH REQUIRED)

  # LLD has a library for each format of object files.  Homebrew has it in a
  # folder of its own.
  foreach(part ELF MinGW COFF MachO Wasm Common)
    find_library(LEM_LLD_${part} lld${part} PATHS ${LLVM_LIBRARY_DIRS} REQUIRED)
    list(APPEND LEM_LLD ${LEM_LLD_${part}})
  endforeach()

  find_path(LEM_LLD_INCLUDE lld/Common/Driver.h HINTS ${LLVM_INCLUDE_DIRS}
            REQUIRED)

  # Where the loader finds it.  Windows loads the DLL, and not what is linked.
  file(REAL_PATH "${LEM_LIBLLVM}" LEM_LLVM_FILE)

  if(WIN32)
    set(LEM_LLVM_FILE "${LLVM_TOOLS_BINARY_DIR}/libLLVM-${LEM_LLVM_VERSION}.dll")
  endif()

  message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION}")
endif()

find_path(LEM_Z3_INCLUDE z3.h REQUIRED)
find_path(LEM_GIT_INCLUDE git2.h REQUIRED)
find_program(LEM_RE2C re2c REQUIRED)

# Only its header is needed to build.  Without the library, a program that needs
# a proof of Z3 is refused.
if(LEM_EMIT)
  find_library(LEM_Z3 z3 REQUIRED)

  if(WIN32)
    cmake_path(GET LEM_Z3 PARENT_PATH folder)
    set(LEM_Z3_FILE "${folder}/../bin/libz3.dll")
  else()
    set(LEM_Z3_FILE "${LEM_Z3}")
  endif()
endif()

add_compile_options(-Wall -Wextra)

if(LEM_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

add_custom_command(
  OUTPUT lex.c
  COMMAND ${LEM_RE2C} -W -b "${PROJECT_SOURCE_DIR}/src/front/lex.re"
          -o "${CMAKE_CURRENT_BINARY_DIR}/lex.c"
  DEPENDS src/front/lex.re VERBATIM)

# The cache knows a compiler by this number of its sources.
file(GLOB LEM_ALL CONFIGURE_DEPENDS src/*.h src/*/*.h src/*/*.c src/*/*.cc
     src/*/*.re)
add_custom_command(
  OUTPUT stamp.h
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/stamp.h"
          "-DMADE=${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}"
          -P "${PROJECT_SOURCE_DIR}/src/stamp.cmake" -- ${LEM_ALL}
  DEPENDS ${LEM_ALL} src/stamp.cmake VERBATIM)

# The compiler.  LLVM and Z3 are only loaded when they are needed.
file(GLOB LEM_SOURCES CONFIGURE_DEPENDS src/*/*.c)
list(FILTER LEM_SOURCES EXCLUDE REGEX "/src/host/")

# What depends on the system that `lem` runs on.
if(WIN32)
  enable_language(RC)
  list(APPEND LEM_SOURCES src/host/windows.c src/host/lem.rc)
elseif(APPLE)
  list(APPEND LEM_SOURCES src/host/unix.c src/host/macos.c)
elseif(CMAKE_SYSTEM_NAME MATCHES "BSD")
  list(APPEND LEM_SOURCES src/host/unix.c src/host/bsd.c)
else()
  list(APPEND LEM_SOURCES src/host/unix.c src/host/linux.c)
endif()

add_executable(lem ${LEM_SOURCES} "${CMAKE_CURRENT_BINARY_DIR}/lex.c"
               "${CMAKE_CURRENT_BINARY_DIR}/stamp.h")
target_include_directories(lem PRIVATE src ${CMAKE_CURRENT_BINARY_DIR}
                           ${LEM_Z3_INCLUDE} ${LEM_GIT_INCLUDE})
target_compile_definitions(lem PRIVATE _GNU_SOURCE
                           LEM_VERSION="${PROJECT_VERSION}"
                           LEM_LLVM="${LEM_LLVM_FILE}"
                           LEM_Z3="${LEM_Z3_FILE}" LEM_STD="${LEM_STD}")
find_package(Threads REQUIRED)
target_link_libraries(lem PRIVATE Threads::Threads ${CMAKE_DL_LIBS})

if(WIN32)
  # The C library of MinGW then knows all formats of C.  `lemgen` uses functions
  # and data of `lem`, which its import library gives.
  target_compile_definitions(lem PUBLIC __USE_MINGW_ANSI_STDIO=1)
  target_link_libraries(lem PRIVATE psapi)
  target_link_options(lem PRIVATE -Wl,--export-all-symbols)
else()
  # With this, the linker of MinGW would export functions as data.
  set_target_properties(lem PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  target_link_libraries(lem PRIVATE m)
endif()

# Or it would leave out what only `lemgen` uses.
if(APPLE)
  target_link_options(lem PRIVATE -Wl,-export_dynamic)
endif()

set_target_properties(lem PROPERTIES ENABLE_EXPORTS ON)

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
# Windows only lets some make links, so it may get a copy.
file(CREATE_LINK "${PROJECT_SOURCE_DIR}/std" "${CMAKE_BINARY_DIR}/std" SYMBOLIC
     RESULT linked)

if(NOT linked EQUAL 0)
  file(COPY "${PROJECT_SOURCE_DIR}/std" DESTINATION "${CMAKE_BINARY_DIR}")
endif()

# What makes machine code.  It uses functions of the compiler, which the linker
# finds in the import library on Windows, and in `lem` itself when it is loaded.
if(LEM_EMIT)
  file(GLOB LEM_EMITTED CONFIGURE_DEPENDS src/emit/*.cc)
  add_library(lemgen MODULE ${LEM_EMITTED})
  target_include_directories(lemgen PRIVATE src)
  target_include_directories(lemgen SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS}
                             ${LEM_LLD_INCLUDE})
  target_compile_options(lemgen PRIVATE -fno-rtti -fno-exceptions
                         -Wno-unused-parameter)
  target_link_libraries(lemgen PRIVATE lem ${LEM_LLD} ${LEM_LIBLLVM})
  set(LEM_EMITTED_TARGET lemgen)

  # LLD is not in a DLL there, and needs these itself.
  if(WIN32)
    target_link_libraries(lemgen PRIVATE z zstd)
  endif()
endif()

install(TARGETS lem RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# A file that an older version had would be a part of its cask.
install(CODE "file(REMOVE_RECURSE
  \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/lem/std\")")
# Running the tests of a cask leaves a cache and results in its folder.
install(DIRECTORY std DESTINATION ${CMAKE_INSTALL_DATADIR}/lem
        PATTERN .lem EXCLUDE
        PATTERN out EXCLUDE
        PATTERN test EXCLUDE)
if(LEM_EMIT)
  install(TARGETS lemgen LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()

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
  DEPENDS lem ${LEM_EMITTED_TARGET} USES_TERMINAL VERBATIM)
