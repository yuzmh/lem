# CMakeLists.txt - Build, test and install Melo.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT
#
#   cmake --workflow --preset release    configure, build and test
#   cmake --build build -t format        the layout of the C code
#   cmake --build build -t bench         measurements against clang and rustc
#   cmake --build build -t fast          a faster compiler, in build/fast

cmake_minimum_required(VERSION 3.25)
project(Melo VERSION 0.1.0 LANGUAGES C CXX
        DESCRIPTION "The compiler of the language Melo")

set(MELO_LLVM_VERSION 23)
set(CMAKE_C_STANDARD 17)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
option(MELO_SANITIZE "Check the memory of the compiler" OFF)
set(MELO_PROFILE "" CACHE STRING "`make` or `use` what is known of its runs")
set(MELO_STD "" CACHE STRING "The repository with the standard casks")
# Without it there is no LLVM to find, and `melo` only checks programs.
option(MELO_EMIT "Build what makes machine code" ON)

include(GNUInstallDirs)

if(MELO_EMIT)
  find_package(LLVM REQUIRED CONFIG
               HINTS /usr/lib/llvm-${MELO_LLVM_VERSION} /usr)

  if(NOT LLVM_VERSION_MAJOR EQUAL MELO_LLVM_VERSION)
    message(FATAL_ERROR "Melo needs LLVM ${MELO_LLVM_VERSION}, and ${LLVM_DIR} "
                        "has ${LLVM_PACKAGE_VERSION}; set LLVM_DIR")
  endif()

  find_library(MELO_LIBLLVM NAMES LLVM LLVM-${MELO_LLVM_VERSION}
               PATHS ${LLVM_LIBRARY_DIRS} NO_DEFAULT_PATH REQUIRED)

  # LLD has a library for each format of object files.  Homebrew has it in a
  # folder of its own.
  foreach(part ELF MinGW COFF MachO Wasm Common)
    find_library(MELO_LLD_${part} lld${part} PATHS ${LLVM_LIBRARY_DIRS} REQUIRED)
    list(APPEND MELO_LLD ${MELO_LLD_${part}})
  endforeach()

  find_path(MELO_LLD_INCLUDE lld/Common/Driver.h HINTS ${LLVM_INCLUDE_DIRS}
            REQUIRED)

  # Where the loader finds it.  Windows loads the DLL, and not what is linked.
  file(REAL_PATH "${MELO_LIBLLVM}" MELO_LLVM_FILE)

  if(WIN32)
    set(MELO_LLVM_FILE "${LLVM_TOOLS_BINARY_DIR}/libLLVM-${MELO_LLVM_VERSION}.dll")
  endif()

  message(STATUS "Using LLVM ${LLVM_PACKAGE_VERSION}")
endif()

find_path(MELO_Z3_INCLUDE z3.h REQUIRED)
find_path(MELO_GIT_INCLUDE git2.h REQUIRED)

# Only its header is needed to build.  Without the library, a program that needs
# a proof of Z3 is refused.
if(MELO_EMIT)
  find_library(MELO_Z3 z3 REQUIRED)

  if(WIN32)
    cmake_path(GET MELO_Z3 PARENT_PATH folder)
    set(MELO_Z3_FILE "${folder}/../bin/libz3.dll")
  else()
    set(MELO_Z3_FILE "${MELO_Z3}")
  endif()
endif()

add_compile_options(-Wall -Wextra)

if(MELO_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# The cache knows a compiler by this number of its sources.
file(GLOB MELO_ALL CONFIGURE_DEPENDS melo.c llvm/*.h llvm/*.cc)
add_custom_command(
  OUTPUT stamp.h
  COMMAND ${CMAKE_COMMAND} "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/stamp.h"
          "-DMADE=${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}"
          -P "${PROJECT_SOURCE_DIR}/llvm/stamp.cmake" -- ${MELO_ALL}
  DEPENDS ${MELO_ALL} llvm/stamp.cmake VERBATIM)

# The compiler in C, which builds the one in `src`.  LLVM and Z3 are only loaded
# when they are needed.
add_executable(melo melo.c "${CMAKE_CURRENT_BINARY_DIR}/stamp.h")

if(WIN32)
  enable_language(RC)
  target_sources(melo PRIVATE llvm/melo.rc)
endif()

target_include_directories(melo PRIVATE llvm ${CMAKE_CURRENT_BINARY_DIR}
                           ${MELO_Z3_INCLUDE} ${MELO_GIT_INCLUDE})
target_compile_definitions(melo PRIVATE _GNU_SOURCE
                           MELO_VERSION="${PROJECT_VERSION}"
                           MELO_LLVM="${MELO_LLVM_FILE}"
                           MELO_Z3="${MELO_Z3_FILE}" MELO_STD="${MELO_STD}")
find_package(Threads REQUIRED)
target_link_libraries(melo PRIVATE Threads::Threads ${CMAKE_DL_LIBS})

if(WIN32)
  # The C library of MinGW then knows all formats of C.  `melogen` uses functions
  # and data of `melo`, which its import library gives.
  target_compile_definitions(melo PUBLIC __USE_MINGW_ANSI_STDIO=1)
  target_link_libraries(melo PRIVATE psapi)
  target_link_options(melo PRIVATE -Wl,--export-all-symbols)
else()
  # With this, the linker of MinGW would export functions as data.
  set_target_properties(melo PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  target_link_libraries(melo PRIVATE m)
endif()

# Or it would leave out what only `melogen` uses.
if(APPLE)
  target_link_options(melo PRIVATE -Wl,-export_dynamic)
endif()

set_target_properties(melo PROPERTIES ENABLE_EXPORTS ON)

# GCC orders the code by what runs of the compiler have shown.
if(MELO_PROFILE STREQUAL make)
  target_compile_options(melo PRIVATE -fprofile-generate -fprofile-update=atomic)
  target_link_options(melo PRIVATE -fprofile-generate)
  # It writes what it has counted when it ends as usual.
  target_compile_definitions(melo PRIVATE MELO_PROFILED)
elseif(MELO_PROFILE STREQUAL use)
  target_compile_options(melo PRIVATE -fprofile-use -fprofile-correction
                         -Wno-missing-profile)
endif()

add_custom_target(fast
  COMMAND ${CMAKE_COMMAND} -DFROM=${PROJECT_SOURCE_DIR}
          -DTO=${CMAKE_BINARY_DIR}/fast -DSTD=${MELO_STD}
          -P "${PROJECT_SOURCE_DIR}/test/fast.cmake" VERBATIM)

# The compiler looks for the standard casks beside it first.
# Windows only lets some make links, so it may get a copy.
file(CREATE_LINK "${PROJECT_SOURCE_DIR}/std" "${CMAKE_BINARY_DIR}/std" SYMBOLIC
     RESULT linked)

if(NOT linked EQUAL 0)
  file(COPY "${PROJECT_SOURCE_DIR}/std" DESTINATION "${CMAKE_BINARY_DIR}")
endif()

# What makes machine code.  It uses functions of the compiler, which the linker
# finds in the import library on Windows, and in `melo` itself when it is loaded.
if(MELO_EMIT)
  file(GLOB MELO_EMITTED CONFIGURE_DEPENDS llvm/*.cc)
  add_library(melogen MODULE ${MELO_EMITTED})
  target_include_directories(melogen PRIVATE llvm)
  target_include_directories(melogen SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS}
                             ${MELO_LLD_INCLUDE})
  target_compile_options(melogen PRIVATE -fno-rtti -fno-exceptions
                         -Wno-unused-parameter)
  target_link_libraries(melogen PRIVATE melo ${MELO_LLD} ${MELO_LIBLLVM})
  set(MELO_EMITTED_TARGET melogen)

  # The same for the compiler in Melo, which shows its own lists.
  add_library(melogen_self MODULE ${MELO_EMITTED})
  set_target_properties(melogen_self PROPERTIES OUTPUT_NAME melogen
                        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/self")
  target_compile_definitions(melogen_self PRIVATE MELO_SELF)
  target_include_directories(melogen_self PRIVATE llvm)
  target_include_directories(melogen_self SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS}
                             ${MELO_LLD_INCLUDE})
  target_compile_options(melogen_self PRIVATE -fno-rtti -fno-exceptions
                         -Wno-unused-parameter)
  target_link_libraries(melogen_self PRIVATE ${MELO_LLD} ${MELO_LIBLLVM})

  # LLD is not in a DLL there, and needs these itself.
  if(WIN32)
    target_link_libraries(melogen PRIVATE z zstd)
    target_link_libraries(melogen_self PRIVATE z zstd)
  endif()
endif()

# The standard casks as the compiler knows them after reading, for each profile.
if(NOT CMAKE_CROSSCOMPILING)
  file(GLOB_RECURSE MELO_CASKS CONFIGURE_DEPENDS std/*/src/*.me)
  file(GLOB MELO_HEADS CONFIGURE_DEPENDS std/*/cask.melo)
  add_custom_command(
    OUTPUT mlib.stamp
    COMMAND ${CMAKE_COMMAND} "-DMELO=$<TARGET_FILE:melo>"
            "-DTO=${CMAKE_BINARY_DIR}/mlib" -P "${PROJECT_SOURCE_DIR}/std/mlib.cmake"
    COMMAND ${CMAKE_COMMAND} -E touch mlib.stamp
    DEPENDS melo std/mlib.cmake ${MELO_CASKS} ${MELO_HEADS} VERBATIM)
  add_custom_target(mlib ALL DEPENDS mlib.stamp)
endif()

install(TARGETS melo RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# A file that an older version had would be a part of its cask.
install(CODE "file(REMOVE_RECURSE
  \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/melo/std\"
  \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_DATADIR}/melo/mlib\")")
install(DIRECTORY "${CMAKE_BINARY_DIR}/mlib"
        DESTINATION ${CMAKE_INSTALL_DATADIR}/melo OPTIONAL)
# Running the tests of a cask leaves a cache and results in its folder.
install(DIRECTORY std DESTINATION ${CMAKE_INSTALL_DATADIR}/melo
        PATTERN mlib.cmake EXCLUDE
        PATTERN out EXCLUDE
        PATTERN test EXCLUDE)
if(MELO_EMIT)
  install(TARGETS melogen LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()

# The tests and the random programs of fuzz.py need Python, and so does `bench`.
find_package(Python REQUIRED COMPONENTS Interpreter)

enable_testing()
add_subdirectory(test)

# The layout of the C code.
find_program(MELO_CLANG_FORMAT NAMES clang-format
             HINTS "${LLVM_TOOLS_BINARY_DIR}")

if(MELO_CLANG_FORMAT)
  file(GLOB MELO_STYLED CONFIGURE_DEPENDS
       melo.c llvm/*.h llvm/*.cc bench/*.c)
  add_custom_target(format COMMAND "${MELO_CLANG_FORMAT}" -i ${MELO_STYLED}
                    VERBATIM)
  add_custom_target(check-format
    COMMAND "${MELO_CLANG_FORMAT}" --dry-run -Werror ${MELO_STYLED} VERBATIM)
endif()

add_custom_target(bench
  COMMAND Python::Interpreter "${PROJECT_SOURCE_DIR}/bench/run.py"
          $<TARGET_FILE:melo>
  DEPENDS melo ${MELO_EMITTED_TARGET} USES_TERMINAL VERBATIM)
