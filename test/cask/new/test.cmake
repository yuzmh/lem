# What `new` makes works at once.
lem(. 0 new one)
lem(. 0 new two -l)

foreach(name one two)
  lem(${name} 0 check)
  lem(${name} 0 test)
  expect("0 failed")
  lem(${name} 0 test -b)
  expect("bench/all::" "%")
endforeach()

lem(one 0 run)
lem(two 0 test)
expect("test/all::doubles")
