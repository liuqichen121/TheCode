# 构建入口：将视觉模块编译成可复用静态库、运行程序和回归测试程序。
# 输入：C++17 编译器、CMake >=3.16、OpenCV >=4.7 及下面列出的组件。
# 步骤：设置语言标准/编译数据库 → 查找 OpenCV → 构建 vision_core → 链接运行/测试/地图工具。
# 结果：vision_node 运行视觉流程，vision_tests 执行测试，vision_make_map 生成地面纹理。
# CTest 基础八项（含距离约束），开启 VISION_WITH_GAZEBO 后增加图像/订阅测试；
# VISION_GAZEBO_CHECKS 另可构建需要运行中世界的物理场景检查工具。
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
    core imgproc imgcodecs videoio video calib3d features2d flann objdetect dnn)

# 公共算法只编译进库，入口和测试共用同一实现，避免复制算法代码。
add_library(vision_core STATIC
    cpp/Geometry.cpp
    cpp/VisionConfig.cpp
    cpp/FrameSource.cpp
    cpp/Localizer.cpp
    cpp/TargetDetector.cpp
    cpp/YoloDetector.cpp
    cpp/ResultPublisher.cpp
    cpp/SyntheticScene.cpp
    cpp/Pipeline.cpp
    cpp/Cooperative.cpp
    cpp/Fleet.cpp
)
find_package(Threads REQUIRED)
target_link_libraries(vision_core PUBLIC Threads::Threads)

# PUBLIC 将头文件路径与 OpenCV 链接依赖传播给使用 vision_core 的目标。
target_include_directories(vision_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/h ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_core PUBLIC ${OpenCV_LIBS})

# 连续 Gazebo 输入为可选依赖；关闭时，普通摄像头/视频/内部合成源照常构建。
option(VISION_WITH_GAZEBO "Enable Gazebo Transport camera input" OFF)
if(VISION_WITH_GAZEBO)
    find_package(gz-transport REQUIRED)
    find_package(gz-msgs REQUIRED)
    target_sources(vision_core PRIVATE cpp/GazeboFrameSource.cpp)
    target_compile_definitions(vision_core PRIVATE VISION_WITH_GAZEBO)
    target_link_libraries(vision_core PUBLIC gz-transport::gz-transport gz-msgs::gz-msgs)
endif()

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

# 以现有流水线测量计算耗时、等帧时间和进程 CPU，不修改生产算法。
add_executable(vision_profile tools/profile_vision.cpp)
target_link_libraries(vision_profile PRIVATE vision_core)

# 可选实机 Gazebo 集成检查：默认关闭，保持普通视觉构建无需 Gazebo 开发包。
option(VISION_GAZEBO_CHECKS "Build the live Gazebo scene checker" OFF)
if(VISION_GAZEBO_CHECKS)
    find_package(gz-transport REQUIRED)
    find_package(gz-msgs REQUIRED)
    add_executable(vision_gazebo_check gazebo/tests/check_scene.cpp)
    target_link_libraries(vision_gazebo_check PRIVATE vision_core
        gz-transport::gz-transport gz-msgs::gz-msgs)
endif()

# 可见的仿真摆位/光心调试面板，真值仅用于显示和显式协同测试，不进入视觉算法。
option(VISION_SIM_CONSOLE "Build the optional Qt/Gazebo fleet control panel" OFF)
if(VISION_SIM_CONSOLE)
    find_package(Qt6 REQUIRED COMPONENTS Widgets)
    find_package(gz-transport REQUIRED)
    find_package(gz-msgs REQUIRED)
    find_package(gz-math REQUIRED)
    add_executable(vision_sim_console gazebo/tools/fleet_console.cpp)
    target_link_libraries(vision_sim_console PRIVATE vision_core Qt6::Widgets
        gz-transport::gz-transport gz-msgs::gz-msgs gz-math::gz-math)
endif()

# 六组针对性回归测试与一个合成端到端自测；均无需连接摄像头。
enable_testing()
if(VISION_WITH_GAZEBO)
    add_executable(vision_gazebo_input_tests tests/gazebo_input_tests.cpp)
    target_link_libraries(vision_gazebo_input_tests PRIVATE vision_core)
    add_test(NAME vision_gazebo_input COMMAND vision_gazebo_input_tests)
    set_tests_properties(vision_gazebo_input PROPERTIES ENVIRONMENT "GZ_PARTITION=vision_input_test")
endif()
add_executable(vision_tests tests/vision_tests.cpp)
target_link_libraries(vision_tests PRIVATE vision_core)
add_executable(vision_cooperative_tests tests/cooperative_tests.cpp)
target_link_libraries(vision_cooperative_tests PRIVATE vision_core)
add_test(NAME vision_cooperative COMMAND vision_cooperative_tests)
foreach(group geometry config synthetic ledger pipeline localization)
    add_test(NAME vision_${group} COMMAND vision_tests ${group})
endforeach()
add_test(NAME vision_selftest
         COMMAND vision_node --selftest 30 --verbose 1
         WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# 验证YOLO输出坐标、类别和NMS；不依赖外部模型文件。
add_executable(vision_yolo_tests tests/yolo_tests.cpp)
target_link_libraries(vision_yolo_tests PRIVATE vision_core)
add_test(NAME vision_yolo COMMAND vision_yolo_tests)

# 保存无标注训练原图，以及独立检查导出的检测模型。
add_executable(vision_capture tools/capture_dataset.cpp)
target_link_libraries(vision_capture PRIVATE vision_core)
add_executable(vision_detect tools/detect_image.cpp)
target_link_libraries(vision_detect PRIVATE vision_core)
