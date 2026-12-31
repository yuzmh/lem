# The cache is right after damage, belongs to one compiler, and has an end.
function(write text)
  file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"${text}\"); }\n")
endfunction()

melo(. 0 new app)
write("one")
melo(app 0 run)
expect("one")

# Half of a file, as after the computer has stopped, is made again.
file(GLOB objects "${WORK}/app/${KEPT}/obj/*")

foreach(object ${objects})
  file(WRITE "${object}" "")
endforeach()

file(REMOVE_RECURSE "${WORK}/app/${OUT}/dev")
melo(app 0 run)
expect("one")

# So is a program.
file(WRITE "${WORK}/app/${OUT}/dev/app" "")
melo(app 0 run)
expect("one")

# A copy of the compiler and of the cache needs nothing new.
get_filename_component(folder "${MELO}" DIRECTORY)
get_filename_component(program "${MELO}" NAME)
file(GLOB library "${folder}/libmelogen.so" "${folder}/libmelogen.dll")
file(COPY "${MELO}" ${library} DESTINATION "${WORK}/bin")
# Windows only lets some make links.
file(CREATE_LINK "${folder}/std" "${WORK}/bin/std" SYMBOLIC RESULT linked)

if(NOT linked EQUAL 0)
  file(COPY "${folder}/std/" DESTINATION "${WORK}/bin/std")
endif()
file(COPY "${WORK}/app/" DESTINATION "${WORK}/copy")
file(REMOVE_RECURSE "${WORK}/copy/${OUT}/dev")
set(MELO "${WORK}/bin/${program}")
melo(copy 0 build -o dev -t)
expect("LLVM for 0 units")

# The oldest files go when there are too many bytes.
set(old "${WORK}/copy/${KEPT}/obj/old")
# Two gigabytes that are a day old.
execute_process(COMMAND "${PYTHON}" -c "import os, sys, time
with open(sys.argv[1], 'wb') as file: file.truncate(2 << 30)
then = time.time() - 86400
os.utime(sys.argv[1], (then, then))" "${old}" COMMAND_ERROR_IS_FATAL ANY)
file(REMOVE "${WORK}/copy/${KEPT}/last/clean")
file(WRITE "${WORK}/copy/src/main.me" "fn main() { println!(\"two\"); }\n")
melo(copy 0 run)
expect("two")

if(EXISTS "${old}")
  message(FATAL_ERROR "the cache has no end")
endif()

file(GLOB objects "${WORK}/copy/${KEPT}/obj/*")

if(NOT objects)
  message(FATAL_ERROR "new files went with the old one")
endif()
