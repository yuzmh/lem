# Several casks in one folder. A command is for all of them in the folder of the
# workspace, and for one of them in its own.
function(replace file old new)
  file(READ "${WORK}/${file}" text)
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${WORK}/${file}" "${text}")
endfunction()

melo(. 0 check -w)
melo(. 0 build)
melo(. 14 run)
melo(app 14 run)
melo(app/src 14 run ${MAX})
melo(. 0 test)
expect("app:" "test/all::works" "words:" "test/all::counts" "maths:")
melo(lib/words 0 test)
expect("1 passed")
melo(. 0 test -k words)
expect("1 passed")
melo(. 1 run -k maths)
melo(. 1 run -k nothing)
expect("no cask `nothing`")

# All that is written is in one place.
foreach(folder app lib/maths lib/words)
  if(EXISTS "${WORK}/${folder}/${OUT}")
    message(FATAL_ERROR "${folder} has folders of its own")
  endif()
endforeach()

melo(app 0 build -p here)

if(NOT EXISTS "${WORK}/app/here")
  message(FATAL_ERROR "-p is not seen from the folder of the user")
endif()

# Versions, and changes in one cask that others use.
melo(. 0 update -l)
expect("app 1.2.0\n  maths 1.2.0\n    words 0.3.0\n  words 0.3.0")
replace(lib/words/src/lib.me "7" "8")
melo(. 17 run)
melo(. 1 test)
expect("FAILED test/all::counts" "test/all::works")
replace(lib/words/src/lib.me "8" "7")

# The sources of the workspace are there for those who ask.
replace(app/cask.melo "words = work" "far = work")
replace(app/src/main.me "words::" "far::")
melo(app 14 run)
replace(app/cask.melo "far = work" "nowhere = work")
melo(app 1 run)
expect("no cask `nowhere`")
replace(app/cask.melo "nowhere = work" "words = work")
replace(app/src/main.me "far::" "words::")

# What is forbidden is so for all casks.
replace(lib/words/cask.melo "0.3.0" "0.3.0\n[feat]\nenable = asm")
melo(lib/words 1 check)
expect("enabled and forbidden")
replace(lib/words/cask.melo "\n[feat]\nenable = asm" "")

# Circles, and two casks of one name.
replace(lib/words/cask.melo "0.3.0" "0.3.0\n[dep]\nmaths = work")
melo(. 1 check -k words)
expect("in a circle")
replace(lib/words/cask.melo "\n[dep]\nmaths = work" "")
replace(lib/words/cask.melo "name = words" "name = maths")
melo(. 1 check)
expect("casks called `maths`")
replace(lib/words/cask.melo "name = maths" "name = words")

# New casks get a place in the list, if no pattern has them.
melo(. 0 new lib/more -l)
melo(. 0 new tool)
file(READ "${WORK}/cask.melo" text)

if(NOT text MATCHES "casks = app lib/\\* tool\n")
  message(FATAL_ERROR "the list is wrong:\n${text}")
endif()

melo(. 0 test)
expect("tool:" "more:")
melo(. 1 run)
expect("-k names the cask to run: app, tool")
melo(. 0 run -k tool)
expect("Hello")

# A new workspace takes all casks in it.
melo(. 0 new -w shop)
melo(shop 0 new front)
melo(shop 0 new back -l)
melo(shop 0 test)
expect("front:" "back:")
melo(shop 0 run)
expect("Hello")
melo(shop/front 0 clean)

if(EXISTS "${WORK}/shop/${OUT}")
  message(FATAL_ERROR "`melo clean` left something")
endif()
