
#库名
project(liuqichen121LIB)

#扫文件
aux_source_directory(. ALL_CXX)

#添加头文件
include_directories(${HEAD_PATH})

#设定库的位置
set(LIBRARY_OUTPUT_PATH ${LIB_PATH})

#编译静态库
add_library(${HEAD_NAME} STATIC ${ALL_CXX})