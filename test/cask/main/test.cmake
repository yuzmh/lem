# A `main` that fails ends with 1.
melo(. 1 run)
melo(. 1 run ${MAX})

file(READ "${WORK}/src/main.me" text)
string(REPLACE "half(10)" "half(8)" text "${text}")
file(WRITE "${WORK}/src/main.me" "${text}")
melo(. 0 run)
melo(. 0 run ${MAX})
