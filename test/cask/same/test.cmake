# The same text gives the same bytes, also without the cache.
lem(. 0 new app)
lem(app 0 build -p a)
lem(app 0 clean)
lem(app 0 build -p b)

file(SHA256 "${WORK}/app/a" a)
file(SHA256 "${WORK}/app/b" b)

if(NOT a STREQUAL b)
  message(FATAL_ERROR "two builds differ")
endif()
