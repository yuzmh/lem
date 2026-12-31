# A cask from Git stays at its commit until `melo update`.
find_program(GIT git)

if(NOT GIT)
  return()
endif()

function(git)
  execute_process(COMMAND "${GIT}" -C "${WORK}/json" -c user.name=t
                  -c user.email=t@t ${ARGN} COMMAND_ERROR_IS_FATAL ANY)
endfunction()

function(commit)
  git(add -A)
  git(commit -qm x)
endfunction()

function(depend rev)
  file(WRITE "${WORK}/app/cask.melo"
       "[cask]\nname = app\n\n[dep]\njson = ${URL}/json ${rev}\n")
endfunction()

git(init -qb main)
commit()
git(tag v1)

depend(main)
melo(app 1 run)
file(READ "${WORK}/app/cask.lock" before)

file(WRITE "${WORK}/json/src/lib.me" "pub fn value() -> i32 { 2 }\n")
commit()
melo(app 0 clean)
melo(app 1 run)
file(READ "${WORK}/app/cask.lock" after)

if(NOT before STREQUAL after)
  message(FATAL_ERROR "cask.lock changed without `melo update`")
endif()

melo(app 0 update)
melo(app 2 run)

# Only the new commit is needed.
melo(app 0 prune)
file(GLOB casks "${WORK}/app/${KEPT}/cask/*")
list(LENGTH casks count)

if(NOT count EQUAL 1)
  message(FATAL_ERROR "`melo prune` left ${casks}")
endif()

melo(app 2 run)

depend(v1)
melo(app 1 run)
melo(app 0 update -l)
expect("json 1.0.0")
depend(v9)
melo(app 1 check)
expect("cannot get")
