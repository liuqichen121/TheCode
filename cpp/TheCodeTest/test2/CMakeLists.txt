
project(FindEnd)

include_directories(${HEAD_PATH})

aux_source_directory(. ALL_CXX)

link_directories(${LIB_PATH})

link_libraries(${HEAD_NAME})
link_libraries(${HEAD_NAME_MAP})

set(EXECUTABLE_OUTPUT_PATH ${EXEC_PATH})

add_executable(RunMap ${ALL_CXX})