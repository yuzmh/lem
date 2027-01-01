# Modules called like something that the compiler knows.
melo(. 0 run)

# Casks called like modules of the standard ones, which still find their own.
melo(unix 0 run)
melo(unix 0 test)
expect("1 passed")
melo(unix 0 check)
