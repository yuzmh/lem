# `add` writes what a cask needs, and only what is there.
lem(. 0 new app)
lem(. 0 new maths -l)
file(MAKE_DIRECTORY "${WORK}/app/src/deep")
file(APPEND "${WORK}/app/cask.lem" "\n[profile max]\nlto = thin\n")

# The path is seen from the cask, and not from where somebody is.
lem(app/src/deep 0 add ../../../maths)
file(READ "${WORK}/app/cask.lem" text)
string(FIND "${text}" "[dep]\nmaths = ../maths\n\n[profile max]" at)

if(at EQUAL -1)
  message(FATAL_ERROR "wrong file:\n${text}")
endif()

lem(app 0 add ../maths -n other)
file(WRITE "${WORK}/app/src/main.em"
     "fn main() {\n    assert!(maths::twice(2) == other::twice(2));\n}\n")
lem(app 0 run)

lem(app 1 add ../maths)
expect("has a `maths` already")
lem(app 1 add ../nothing)
expect("there is no folder")
lem(app 1 add . -n self)
expect("cannot need itself")
lem(app 1 add)

# In a workspace, a name is enough.
file(MAKE_DIRECTORY "${WORK}/all")
lem(all 0 new -w .)
lem(all 0 new one)
lem(all 0 new two -l)
lem(all/one 0 add two)
expect("two = work")
lem(all/one 0 check)
