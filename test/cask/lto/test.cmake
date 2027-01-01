# LTO is only for those who ask, by a section or a flag, and changes no result.
foreach(level raw dev min "max;-l;none")
  melo(. 0 run -t -o ${level})
  expect("1three\n2two\n3one" "ms  linker\n")
endforeach()

foreach(flags "max" "max;-l;full" "min;-l;thin")
  melo(. 0 run -t -o ${flags})
  expect("1three\n2two\n3one" "linker and LTO")
endforeach()
