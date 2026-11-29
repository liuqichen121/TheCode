
#设置CMake最低版本
cmake_minimum_required(VERSION 4.5.0)
#c++编译器版本
set(CMAKE_CXX_STANDARD 20)

#项目名
project(TheCodeTest)

#运行库位置
set(LIB_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lib)
#可执行文件生成位置
set(EXEC_PATH ${CMAKE_CURRENT_SOURCE_DIR}/bin)
#头文件目录
set(HEAD_PATH ${CMAKE_CURRENT_SOURCE_DIR}/include)

#定义变量
set(HEAD_NAME liuqichen121)

set(HEAD_NAME_MAP TheMap)

set(TestRun TestRun)

#添加子目录
add_subdirectory(liuqichen121)

add_subdirectory(TheMap)

add_subdirectory(test2)

add_subdirectory(test)