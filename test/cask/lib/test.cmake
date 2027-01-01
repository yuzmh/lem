# What is known of the standard casks comes from a file, until they change.
get_filename_component(folder "${MELO}" DIRECTORY)
get_filename_component(program "${MELO}" NAME)
file(GLOB library "${folder}/libmelogen.so" "${folder}/libmelogen.dll")
file(COPY "${MELO}" ${library} DESTINATION "${WORK}/bin")
# What stands there can be a link to the sources, which have to stay as they are.
file(REAL_PATH "${folder}/std" std)
file(COPY "${std}/" DESTINATION "${WORK}/bin/std")

if(IS_SYMLINK "${WORK}/bin/std")
  message(FATAL_ERROR "this would change the sources")
endif()

file(READ "${WORK}/bin/std/std/src/lib.me" library)
set(MELO "${WORK}/bin/${program}")

function(change body)
  file(WRITE "${WORK}/bin/std/std/src/lib.me" "${library}\npub fn which() -> u32 { ${body} }\n")
endfunction()

melo(. 0 new app)
file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"this is \", std::which()); }\n")
melo(app 1 check)
expect("which")

change(1)
melo(app 0 run)
expect("this is 1")
melo(app 0 build)
melo(app 0 build -t)
expect("nothing has changed")

change(2)
melo(app 0 check)
melo(app 0 run)
expect("this is 2")

# An error there is one of who uses it.
change("no")
melo(app 1 check)
expect("there is no `no`")
file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"alone\"); }\n")
melo(app 0 run)
expect("alone")

# A damaged file is made again.
change(3)
file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"this is \", std::which()); }\n")
melo(app 0 run)
file(GLOB files "${WORK}/app/${KEPT}/lib/*")

if(NOT files)
  message(FATAL_ERROR "there is no file for the standard casks")
endif()

foreach(file ${files})
  file(WRITE "${file}" "no")
endforeach()

file(REMOVE_RECURSE "${WORK}/app/${OUT}/dev")
melo(app 0 run)
expect("this is 3")

# For the standard casks, it is no test when those of another cask run.
change("if when!(test) { 9 } else { 4 }")
file(WRITE "${WORK}/app/src/main.me"
     "fn main() {}\n#[test]\nfn runs() { assert!(when!(test) && std::which() == 4); }\n")
melo(app 0 test)

# The files that come with `melo` are right in any folder, until something changes.
if(NOT EXISTS "${folder}/mlib")
  return()
endif()

function(kept many)
  file(GLOB files "${WORK}/app/${KEPT}/lib/*.mlib")
  list(LENGTH files n)

  if(NOT n EQUAL many)
    message(FATAL_ERROR "the cask has ${n} files for the standard casks, not ${many}")
  endif()
endfunction()

file(COPY "${folder}/mlib" DESTINATION "${WORK}/bin")
file(COPY "${std}/std/src/lib.me" DESTINATION "${WORK}/bin/std/std/src")
file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"this is \", 5); }\n")
file(REMOVE_RECURSE "${WORK}/app/${OUT}")
melo(app 0 check)
melo(app 0 run)
melo(app 0 build)
kept(0)

change(6)
file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"this is \", std::which()); }\n")
melo(app 0 run)
expect("this is 6")
kept(1)
