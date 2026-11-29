
#运行文件项目名
project(test)

#扫文件
aux_source_directory(. ALL_CXX)

#添加头文件
include_directories(${HEAD_PATH})

#链接库的地址
link_directories(${LIB_PATH})
#链接库
link_libraries(${HEAD_NAME})

#设定可执行文件的生成位置
set(EXECUTABLE_OUTPUT_PATH ${EXEC_PATH})
#生成可执行文件
add_executable(${TestRun} ${ALL_CXX})