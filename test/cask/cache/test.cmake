# The cache is right after damage, belongs to one compiler, and has an end.
function(write text)
  file(WRITE "${WORK}/app/src/main.em" "fn main() { println!(\"${text}\"); }\n")
endfunction()

lem(. 0 new app)
write("one")
lem(app 0 run)
expect("one")

# Half of a file, as after the computer has stopped, is made again.
file(GLOB objects "${WORK}/app/.lem/obj/*")

foreach(object ${objects})
  file(WRITE "${object}" "")
endforeach()

file(REMOVE_RECURSE "${WORK}/app/${OUT}")
lem(app 0 run)
expect("one")

# So is a program.
file(WRITE "${WORK}/app/${OUT}/dev/app" "")
lem(app 0 run)
expect("one")

# A copy of the compiler and of the cache needs nothing new.
get_filename_component(folder "${LEM}" DIRECTORY)
file(COPY "${LEM}" "${folder}/liblemgen.so" DESTINATION "${WORK}/bin")
file(CREATE_LINK "${folder}/std" "${WORK}/bin/std" SYMBOLIC)
file(COPY "${WORK}/app/" DESTINATION "${WORK}/copy")
file(REMOVE_RECURSE "${WORK}/copy/${OUT}")
set(LEM "${WORK}/bin/lem")
lem(copy 0 build -o dev -t)
expect("LLVM for 0 units")

# The oldest files go when there are too many bytes.
set(old "${WORK}/copy/.lem/obj/old")
execute_process(COMMAND truncate -s 2G "${old}" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND touch -d "1 day ago" "${old}" COMMAND_ERROR_IS_FATAL ANY)
file(REMOVE "${WORK}/copy/.lem/last/clean")
file(WRITE "${WORK}/copy/src/main.em" "fn main() { println!(\"two\"); }\n")
lem(copy 0 run)
expect("two")

if(EXISTS "${old}")
  message(FATAL_ERROR "the cache has no end")
endif()

file(GLOB objects "${WORK}/copy/.lem/obj/*")

if(NOT objects)
  message(FATAL_ERROR "new files went with the old one")
endif()
