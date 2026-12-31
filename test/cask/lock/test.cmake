# A cask from Git stays at its commit until `lem update`.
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
  file(WRITE "${WORK}/app/cask.lem"
       "[cask]\nname = app\n\n[dep]\njson = file://${WORK}/json ${rev}\n")
endfunction()

git(init -qb main)
commit()
git(tag v1)

depend(main)
lem(app 1 run)
file(READ "${WORK}/app/cask.lock" before)

file(WRITE "${WORK}/json/src/lib.em" "pub fn value() -> i32 { 2 }\n")
commit()
lem(app 0 clean)
lem(app 1 run)
file(READ "${WORK}/app/cask.lock" after)

if(NOT before STREQUAL after)
  message(FATAL_ERROR "cask.lock changed without `lem update`")
endif()

lem(app 0 update)
lem(app 2 run)

# Only the new commit is needed.
lem(app 0 prune)
file(GLOB casks "${WORK}/app/.lem/cask/*")
list(LENGTH casks count)

if(NOT count EQUAL 1)
  message(FATAL_ERROR "`lem prune` left ${casks}")
endif()

lem(app 2 run)

depend(v1)
lem(app 1 run)
lem(app 0 update -l)
expect("json 1.0.0")
depend(v9)
lem(app 1 check)
expect("cannot get")
