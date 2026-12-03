cmake_minimum_required(VERSION 3.16)

project(car_vision LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

find_package(OpenCV 4.7 REQUIRED COMPONENTS
    core imgproc imgcodecs videoio video calib3d features2d flann objdetect)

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

target_include_directories(vision_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/h ${OpenCV_INCLUDE_DIRS})
target_link_libraries(vision_core PUBLIC ${OpenCV_LIBS})

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(vision_core PRIVATE
        -Wall -Wextra -Wno-unused-parameter
        -Wno-deprecated-enum-enum-conversion)
endif()

add_executable(vision_node cpp/main.cpp)
target_link_libraries(vision_node PRIVATE vision_core)

# 无摄像头自测：合成场地验证定位精度与识别召回
enable_testing()
add_executable(vision_tests tests/vision_tests.cpp)
target_link_libraries(vision_tests PRIVATE vision_core)
foreach(group geometry config synthetic ledger pipeline localization)
    add_test(NAME vision_${group} COMMAND vision_tests ${group})
endforeach()
add_test(NAME vision_selftest
         COMMAND vision_node --selftest 30 --verbose 1
         WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
