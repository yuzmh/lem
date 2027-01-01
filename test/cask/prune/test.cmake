# `melo prune` keeps what the programs that are there are made of.
function(objects name)
  file(GLOB all "${WORK}/app/${KEPT}/obj/*")
  list(LENGTH all count)
  set(${name} ${count} PARENT_SCOPE)
endfunction()

function(write text)
  file(WRITE "${WORK}/app/src/main.me" "${text}\nfn main() { println!(\"one\"); }\n")
endfunction()

melo(. 0 new app)
melo(app 0 prune)
expect("removed 0 files")

write("")
melo(app 0 build -o dev)
melo(app 0 build -o max)
objects(first)

# The parts of a program that was built again are of no use.
file(APPEND "${WORK}/app/src/main.me" "#[expose] fn more() -> i32 { 2 }\n")
melo(app 0 build -o dev)
objects(both)
melo(app 0 prune)
objects(left)

if(NOT both GREATER first OR NOT left EQUAL first)
  message(FATAL_ERROR "${first} objects, then ${both}, and ${left} are left")
endif()

melo(app 0 prune)
expect("removed 0 files")

# What is left is enough: a comment compiles nothing.
file(APPEND "${WORK}/app/src/main.me" "// The end.\n")
melo(app 0 build -o dev -t)
expect("LLVM for 0 units")

# Without programs, nothing is needed.
file(REMOVE_RECURSE "${WORK}/app/${OUT}/dev" "${WORK}/app/${OUT}/max")
melo(app 0 prune)
objects(left)

if(NOT left EQUAL 0)
  message(FATAL_ERROR "${left} objects are left")
endif()

melo(app 0 run)
expect("one")
