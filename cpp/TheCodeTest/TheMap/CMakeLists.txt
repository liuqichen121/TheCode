
project(TheMapLIB)

aux_source_directory(. ALL_CXX)

include_directories(${TheHead})

set(LIBRARY_OUTPUT_PATH ${LIB_PATH})

add_library(${HEAD_NAME_MAP} SHARED ${ALL_CXX})