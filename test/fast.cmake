# fast.cmake - Builds a compiler in TO that knows how it usually runs.
#
# Part of the Melo project, under the MIT License.
# SPDX-License-Identifier: MIT

# Configures and builds the compiler with PROFILE.
function(build profile)
  execute_process(COMMAND ${CMAKE_COMMAND} -S "${FROM}" -B "${TO}" -G Ninja
                          -DCMAKE_BUILD_TYPE=Release -DMELO_PROFILE=${profile}
                          "-DMELO_STD=${STD}" --log-level=ERROR
                  COMMAND_ERROR_IS_FATAL ANY)
  execute_process(COMMAND ${CMAKE_COMMAND} --build "${TO}"
                  COMMAND_ERROR_IS_FATAL ANY)
endfunction()

build(make)
file(GLOB files "${FROM}/test/run/*.me")
file(MAKE_DIRECTORY "${TO}/work")

foreach(file ${files})
  execute_process(COMMAND "${TO}/melo" check "${file}" WORKING_DIRECTORY "${TO}/work"
                  OUTPUT_QUIET ERROR_QUIET)
endforeach()

file(GLOB files "${FROM}/bench/*.me")

foreach(file ${files})
  execute_process(COMMAND "${TO}/melo" build -p bench "${file}"
                  WORKING_DIRECTORY "${TO}/work" COMMAND_ERROR_IS_FATAL ANY)
endforeach()

build(use)
