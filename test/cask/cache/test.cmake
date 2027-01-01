# The cache is right after damage, belongs to one compiler, and has an end.
function(write text)
  file(WRITE "${WORK}/app/src/main.me" "fn main() { println!(\"${text}\"); }\n")
endfunction()

melo(. 0 new app)
write("one")
melo(app 0 run)
expect("one")

# A field in a field is elsewhere when the one before it is smaller, with the same name, number
# and size of the whole.
foreach(first u32 u16)
  set(last "")
  set(make "fn inner() -> Inner { Inner { x: 1, y: 2 } }")

  if(first STREQUAL "u16")
    set(last ", pub z: u32")
    set(make "fn inner() -> Inner { Inner { x: 1, y: 2, z: 9 } }")
  endif()

  file(WRITE "${WORK}/part/cask.melo" "name = part\n")
  file(WRITE "${WORK}/part/src/main.me" "#[repr(c)]
pub struct Inner { pub x: ${first}, pub y: u16${last} }
pub struct Outer { pub a: Inner, pub b: u32 }

${make}

#[inline(never)]
fn make() -> Outer { Outer { a: inner(), b: 3 } }

fn main() { println!(far::read(&make())); more::all(); }
")
  file(WRITE "${WORK}/part/src/far.me" "use {Inner, Outer};

#[inline(never)]
pub fn read(all: &Outer) -> u32 { all.a.y as u32 * 10 + all.b }
")

  # Enough functions for more than one unit.
  set(more "")

  foreach(i RANGE 40)
    string(APPEND more "#[inline(never)]\npub fn add${i}(x: u32) -> u32 { x + ${i} }\n")
  endforeach()

  string(APPEND more "pub fn all() { let mut n = 0u32;\n")

  foreach(i RANGE 40)
    string(APPEND more "n += add${i}(n) % 7;\n")
  endforeach()

  file(WRITE "${WORK}/part/src/more.me" "${more}assert!(n > 0); }\n")
  melo(part 0 run)
  expect("23")
endforeach()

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
