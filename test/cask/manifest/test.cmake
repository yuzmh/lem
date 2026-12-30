# Mistakes in `cask.lem`, and what it forbids.
function(refused text what)
  file(WRITE "${WORK}/cask.lem" "${text}")
  lem(. 1 check)
  expect("${what}")
endfunction()

refused("name = app\nforbid = mem\n" "forbidden")
refused("name = app\nnam = x\n" "no key `nam`")
refused("name = 1x\n" "small letters")
refused("version = 1\n" "needs a `name`")
refused("name = app\n[what]\n" "no section")
refused("name = app\nenable = f17\n" "no feature")
refused("name = app\n[fast]\nlto = much\n" "thin")
refused("name = app\nprofile\n" "key = value")

lem(. 1 nothing)
lem(. 1 build --release)
