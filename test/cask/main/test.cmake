# A `main` that fails ends with 1.
lem(. 1 run)
lem(. 1 run ${MAX})

file(READ "${WORK}/src/main.em" text)
string(REPLACE "half(10)" "half(8)" text "${text}")
file(WRITE "${WORK}/src/main.em" "${text}")
lem(. 0 run)
lem(. 0 run ${MAX})
