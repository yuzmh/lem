# The same text gives the same bytes, also without the cache.
melo(. 0 new app)
melo(app 0 build -p a)
file(SHA256 "${WORK}/app/a" a)

# The name is a part of the bytes on macOS.
melo(app 0 clean)
melo(app 0 build -p a)
file(SHA256 "${WORK}/app/a" b)

if(NOT a STREQUAL b)
  message(FATAL_ERROR "two builds differ")
endif()
