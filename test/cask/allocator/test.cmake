# The program gives all memory itself.
lem(. 4 run)

file(READ "${WORK}/src/main.em" main)
string(REPLACE "Heap<4096> = Heap::new()" "u32 = 1" main "${main}")
string(REPLACE "MEMORY.left()" "0" main "${main}")
file(WRITE "${WORK}/src/main.em" "${main}")
lem(. 1 check)
expect("it gives no memory")
