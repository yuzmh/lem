# Several casks in one folder. A command is for all of them in the folder of the
# workspace, and for one of them in its own.
function(replace file old new)
  file(READ "${WORK}/${file}" text)
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${WORK}/${file}" "${text}")
endfunction()

lem(. 0 check -w)
lem(. 0 build)
lem(. 14 run)
lem(app 14 run)
lem(app/src 14 run ${MAX})
lem(. 0 test)
expect("app:" "test/all::works" "words:" "test/all::counts" "maths:")
lem(lib/words 0 test)
expect("1 passed")
lem(. 0 test -k words)
expect("1 passed")
lem(. 1 run -k maths)
lem(. 1 run -k nothing)
expect("no cask `nothing`")

# All that is written is in one place.
foreach(folder app lib/maths lib/words)
  if(EXISTS "${WORK}/${folder}/${OUT}" OR EXISTS "${WORK}/${folder}/${HIDDEN}")
    message(FATAL_ERROR "${folder} has folders of its own")
  endif()
endforeach()

lem(app 0 build -p here)

if(NOT EXISTS "${WORK}/app/here")
  message(FATAL_ERROR "-p is not seen from the folder of the user")
endif()

# Versions, and changes in one cask that others use.
lem(. 0 update -l)
expect("app 1.2.0\n  maths 1.2.0\n    words 0.3.0\n  words 0.3.0")
replace(lib/words/src/lib.em "7" "8")
lem(. 17 run)
lem(. 1 test)
expect("FAILED test/all::counts" "test/all::works")
replace(lib/words/src/lib.em "8" "7")

# The sources of the workspace are there for those who ask.
replace(app/cask.lem "words = work" "far = work")
replace(app/src/main.em "words::" "far::")
lem(app 14 run)
replace(app/cask.lem "far = work" "nowhere = work")
lem(app 1 run)
expect("no cask `nowhere`")
replace(app/cask.lem "nowhere = work" "words = work")
replace(app/src/main.em "far::" "words::")

# What is forbidden is so for all casks.
replace(lib/words/cask.lem "0.3.0" "0.3.0\n[feat]\nenable = asm")
lem(lib/words 1 check)
expect("enabled and forbidden")
replace(lib/words/cask.lem "\n[feat]\nenable = asm" "")

# Circles, and two casks of one name.
replace(lib/words/cask.lem "0.3.0" "0.3.0\n[dep]\nmaths = work")
lem(. 1 check -k words)
expect("in a circle")
replace(lib/words/cask.lem "\n[dep]\nmaths = work" "")
replace(lib/words/cask.lem "name = words" "name = maths")
lem(. 1 check)
expect("casks called `maths`")
replace(lib/words/cask.lem "name = maths" "name = words")

# New casks get a place in the list, if no pattern has them.
lem(. 0 new lib/more -l)
lem(. 0 new tool)
file(READ "${WORK}/cask.lem" text)

if(NOT text MATCHES "casks = app lib/\\* tool\n")
  message(FATAL_ERROR "the list is wrong:\n${text}")
endif()

lem(. 0 test)
expect("tool:" "more:")
lem(. 1 run)
expect("-k names the cask to run: app, tool")
lem(. 0 run -k tool)
expect("Hello")

# A new workspace takes all casks in it.
lem(. 0 new -w shop)
lem(shop 0 new front)
lem(shop 0 new back -l)
lem(shop 0 test)
expect("front:" "back:")
lem(shop 0 run)
expect("Hello")
lem(shop/front 0 clean)

if(EXISTS "${WORK}/shop/${OUT}")
  message(FATAL_ERROR "`lem clean` left something")
endif()
