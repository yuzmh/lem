# Modules, privacy, and a cask beside this one. Changes are seen, wherever they
# are.
function(replace file old new)
  file(READ "${WORK}/${file}" text)
  string(REPLACE "${old}" "${new}" text "${text}")
  file(WRITE "${WORK}/${file}" "${text}")
endfunction()

lem(app 15 run)
lem(app 15 run ${FAST})

replace(app/src/main.em "twice(4)" "twice(5)")
lem(app 17 run)
replace(maths/src/area.em "w * h }" "w * h + 1 }")
lem(app 18 run)
lem(app 18 run ${FAST})
replace(app/src/tools.em "x * 2" "x * 3")
lem(app 23 run)
lem(app 23 run)

# What is private or missing is an error that names it.
function(refused text what)
  file(WRITE "${WORK}/app/src/main.em" "${text}")
  lem(app 1 check)
  expect("${what}")
endfunction()

refused("fn main() { tools::own(); }\n" own)
refused("fn main() { maths::hidden(); }\n" hidden)
refused("use nowhere::x;\nfn main() {}\n" nowhere)
