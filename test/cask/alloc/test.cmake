# The program gives all memory itself.
melo(. 4 run)

file(READ "${WORK}/src/main.me" main)
string(REPLACE "Heap<4096> = Heap::new()" "u32 = 1" main "${main}")
string(REPLACE "MEMORY.left()" "0" main "${main}")
file(WRITE "${WORK}/src/main.me" "${main}")
melo(. 1 check)
expect("it gives no memory")
