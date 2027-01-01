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
