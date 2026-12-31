# fast.cmake - Builds a compiler in TO that knows how it usually runs.
#
# Part of the LEM project, under the MIT License.
# SPDX-License-Identifier: MIT

# Configures and builds the compiler with PROFILE.
function(build profile)
  execute_process(COMMAND ${CMAKE_COMMAND} -S "${FROM}" -B "${TO}" -G Ninja
                          -DCMAKE_BUILD_TYPE=Release -DLEM_PROFILE=${profile}
                          "-DLEM_STD=${STD}" --log-level=ERROR
                  COMMAND_ERROR_IS_FATAL ANY)
  execute_process(COMMAND ${CMAKE_COMMAND} --build "${TO}"
                  COMMAND_ERROR_IS_FATAL ANY)
endfunction()

build(make)
file(GLOB files "${FROM}/test/run/*.em" "${FROM}/test/bad/*.em")
file(MAKE_DIRECTORY "${TO}/work")

foreach(file ${files})
  execute_process(COMMAND "${TO}/lem" check "${file}" WORKING_DIRECTORY "${TO}/work"
                  OUTPUT_QUIET ERROR_QUIET)
endforeach()

file(GLOB files "${FROM}/bench/*.em")

foreach(file ${files})
  execute_process(COMMAND "${TO}/lem" build -p bench "${file}"
                  WORKING_DIRECTORY "${TO}/work" COMMAND_ERROR_IS_FATAL ANY)
endforeach()

build(use)
