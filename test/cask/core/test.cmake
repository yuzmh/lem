# Another `core`, and one from the net.
set(std "${ROOT}/std")

function(take name to)
  file(COPY "${std}/${name}/src" "${std}/${name}/cask.melo"
       DESTINATION "${WORK}/${to}")
endfunction()

take(core mine)
file(APPEND "${WORK}/mine/src/mem.me" "pub fn special() -> i32 { 42 }\n")
melo(own 42 run)

find_program(GIT git)

if(NOT GIT)
  return()
endif()

take(core net/std/core)
take(alloc net/std/alloc)
take(std net/std/std)
take(os net/std/os)
melo(. 0 -v)
string(REGEX REPLACE "^[^ ]+ ([^ \n]+).*" "\\1" version "${out}")

foreach(command "init;-qb;main" "add;-A" "commit;-qm;x" "tag;v${version}")
  execute_process(COMMAND "${GIT}" -C "${WORK}/net" -c user.name=t
                  -c user.email=t@t ${command} COMMAND_ERROR_IS_FATAL ANY)
endforeach()

set(ENV{MELO_STD} "${URL}/net")
set(ENV{MELO_HOME} "${WORK}/home")
melo(far 7 run)

if(NOT EXISTS "${WORK}/home/${version}/core/cask.melo")
  message(FATAL_ERROR "`core` was not kept in MELO_HOME")
endif()

# Now it is here, and the net is not needed.
file(REMOVE_RECURSE "${WORK}/net")
file(WRITE "${WORK}/far/src/main.me"
     "fn main() -> i32 { alloc::Box::new(8).into() }\n")
melo(far 8 run)
