# Modules, privacy, and a cask beside this one. Changes are seen, wherever they
# are.
function(replace file old new)
  file(READ "${WORK}/${file}" text)
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${WORK}/${file}" "${text}")
endfunction()

melo(app 15 run)
melo(app 15 run ${MAX})

replace(app/src/main.me "twice(4)" "twice(5)")
melo(app 17 run)
replace(maths/src/area.me "w * h }" "w * h + 1 }")
melo(app 18 run)
melo(app 18 run ${MAX})
replace(app/src/tools.me "x * 2" "x * 3")
melo(app 23 run)
melo(app 23 run)

# What is private or missing is an error that names it.
function(refused text what)
  file(WRITE "${WORK}/app/src/main.me" "${text}")
  melo(app 1 check)
  expect("${what}")
endfunction()

refused("fn main() { tools::own(); }\n" own)
refused("fn main() { maths::hidden(); }\n" hidden)
refused("use nowhere::x;\nfn main() {}\n" nowhere)

# The items of a folder can be in `mod.me` inside it, but not in two files.
file(WRITE "${WORK}/app/src/main.me"
     "fn main() -> i32 { shapes::side() + shapes::area::of(3) }\n")
file(WRITE "${WORK}/app/src/shapes/area.me" "pub fn of(x: i32) -> i32 { x * x }\n")
file(WRITE "${WORK}/app/src/shapes/mod.me" "pub fn side() -> i32 { area::of(2) }\n")
melo(app 13 run)
melo(app 0 check)
replace(app/src/shapes/mod.me "of(2)" "of(1)")
melo(app 10 run)
file(WRITE "${WORK}/app/src/shapes.me" "")
melo(app 1 check)
expect("are both the module `shapes`")

# What a macro of another file makes can be used, though its turn comes later.
file(REMOVE_RECURSE "${WORK}/app/src/shapes" "${WORK}/app/src/shapes.me")
file(WRITE "${WORK}/app/src/main.me" "use tools::made;\nfn main() -> i32 { made() }\n")
file(WRITE "${WORK}/app/src/tools.me"
     "macro m() -> Items { quote { pub fn made() -> i32 { 5 } } }\nm!();\n")
melo(app 5 run)
