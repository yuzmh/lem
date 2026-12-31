# `add` writes what a cask needs, and only what is there.
melo(. 0 new app)
melo(. 0 new maths -l)
file(MAKE_DIRECTORY "${WORK}/app/src/deep")
file(APPEND "${WORK}/app/cask.melo" "\n[profile max]\nlto = thin\n")

# The path is seen from the cask, and not from where somebody is.
melo(app/src/deep 0 add ../../../maths)
file(READ "${WORK}/app/cask.melo" text)
string(FIND "${text}" "[dep]\nmaths = ../maths\n\n[profile max]" at)

if(at EQUAL -1)
  message(FATAL_ERROR "wrong file:\n${text}")
endif()

melo(app 0 add ../maths -n other)
file(WRITE "${WORK}/app/src/main.me"
     "fn main() {\n    assert!(maths::twice(2) == other::twice(2));\n}\n")
melo(app 0 run)

melo(app 1 add ../maths)
expect("has a `maths` already")
melo(app 1 add ../nothing)
expect("there is no folder")
melo(app 1 add . -n self)
expect("cannot need itself")
melo(app 1 add)

# In a workspace, a name is enough.
file(MAKE_DIRECTORY "${WORK}/all")
melo(all 0 new -w .)
melo(all 0 new one)
melo(all 0 new two -l)
melo(all/one 0 add two)
expect("two = work")
melo(all/one 0 check)
