# The program gives all memory itself.
lem(. 4 run)

file(READ "${WORK}/src/main.em" main)
string(REPLACE "Bump<4096> = Bump::new()" "u32 = 1" main "${main}")
string(REPLACE "(4096 - MEMORY.left()) as i32" "0" main "${main}")
file(WRITE "${WORK}/src/main.em" "${main}")
lem(. 1 check)
expect("it gives no memory")
