# A build.me runs before its cask is built, and again when what it watches has changed.
melo(app 0 run)
expect("the words are ready for dev" "2 true yellow 7")
melo(app 0 run -t)
expect("nothing has changed" "2 true yellow 7")

file(WRITE "${WORK}/app/data/words" "one\ntwo\nthree\n")
melo(app 0 run)
expect("the words are ready" "3 true yellow 7")
file(WRITE "${WORK}/app/data/more" "")
melo(app 0 check)
expect("the words are ready")
melo(app 0 run -o max)
expect("the words are ready for max" "3 true yellow 7")

# One that fails ends the build, and a wrong one says where.
file(WRITE "${WORK}/dep/bad" "")
file(APPEND "${WORK}/dep/build.me" "// Again.\n")
melo(app 1 build)
expect("this cannot be made" "../dep/build.me ended with 3")
file(WRITE "${WORK}/dep/build.me" "fn main() { no }\n")
melo(app 1 build)
expect("there is no `no`")
