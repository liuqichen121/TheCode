# 构建入口：将视觉模块编译成可复用静态库、运行程序和回归测试程序。
# 输入：C++17 编译器、CMake >=3.16、OpenCV >=4.7 及下面列出的组件。
# 步骤：设置语言标准/编译数据库 → 查找 OpenCV → 构建 vision_core → 链接两个入口。
# 结果：vision_node 运行视觉流程，vision_tests 执行分组测试；CTest 注册共七项测试。
# compile_commands.json 由 CMake 自动生成，供 clangd 获得真实头文件路径和编译参数。
# 默认采用 Release；此脚本只定义构建规则，配置参数仍由运行时 JSON/命令行提供。

cmake_minimum_required(VERSION 3.16)

project(car_vision LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# clangd 的编译数据库；不需要 Microsoft C/C++ 扩展提供补全。
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(OpenCV 4.7 REQUIRED COMPONENTS
    core imgproc imgcodecs videoio video calib3d features2d flann objdetect)

# 公共算法只编译进库，入口和测试共用同一实现，避免复制算法代码。
add_library(vision_core STATIC
    cpp/Geometry.cpp
    cpp/VisionConfig.cpp
    cpp/FrameSource.cpp
    cpp/Localizer.cpp
    cpp/TargetDetector.cpp
    cpp/ResultPublisher.cpp
    cpp/SyntheticScene.cpp
    cpp/Pipeline.cpp
)

# PUBLIC 将头文件路径与 OpenCV 链接依赖传播给使用 vision_core 的目标。
target_include_directories(vision_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/h ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_core PUBLIC ${OpenCV_LIBS})

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vision_core PRIVATE
        -Wall -Wextra -Wno-unused-parameter
        -Wno-deprecated-enum-enum-conversion)
endif()

add_executable(vision_node cpp/main.cpp)
target_link_libraries(vision_node PRIVATE vision_core)

# 为 Gazebo 生成可重复的代理场地图案；不依赖 Gazebo，因此普通构建也能使用。
add_executable(vision_make_map tools/make_gazebo_map.cpp)
target_link_libraries(vision_make_map PRIVATE vision_core)

# 六组针对性回归测试与一个合成端到端自测；均无需连接摄像头。
enable_testing()
add_executable(vision_tests tests/vision_tests.cpp)
target_link_libraries(vision_tests PRIVATE vision_core)
foreach(group geometry config synthetic ledger pipeline localization)
    add_test(NAME vision_${group} COMMAND vision_tests ${group})
endforeach()
add_test(NAME vision_selftest
         COMMAND vision_node --selftest 30 --verbose 1
         WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
