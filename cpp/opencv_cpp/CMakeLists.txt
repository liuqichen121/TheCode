cmake_minimum_required(VERSION 3.10)

project(opencv_examples LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenCV REQUIRED)

function(add_opencv_example target source)
    add_executable(${target} ${ARGN} ${source})
    target_include_directories(${target} SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(${target} PRIVATE ${OpenCV_LIBS})
endfunction()

add_opencv_example(code_run opencv_BGR_gray.cpp)
add_opencv_example(opencv_mp4_in opencv_mp4_in.cpp)
add_opencv_example(opencv_mp4_player opencv_mp4_player.cpp)

# Keep the unfinished car-detection example in the compilation database without building it by default.
add_opencv_example(opencv_Check_car opencv_Check_car.cpp EXCLUDE_FROM_ALL)