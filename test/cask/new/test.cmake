# What `new` makes works at once.
melo(. 0 new one)
melo(. 0 new two -l)

foreach(name one two)
  melo(${name} 0 check)
  melo(${name} 0 test)
  expect("0 failed")
  melo(${name} 0 bench)
  expect("bench/all::" "%")
endforeach()

melo(one 0 run)
melo(two 0 test)
expect("test/all::doubles")
