cmake_minimum_required(VERSION 3.17)
project(mini_ros2 VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # IDE / clangd 자동완성용

option(MINI_ROS2_BUILD_TESTS "Build tests" ON) # add_subdirectory 보다 위에 있어야 함
if(MINI_ROS2_BUILD_TESTS)
  enable_testing() 
endif()

include(cmake/MiniRos2Module.cmake)

# 아래 층부터 순서대로 등록한다
add_subdirectory(interface)   # L0
add_subdirectory(core)        # L1
add_subdirectory(topic)       # L2
add_subdirectory(service)     # L2
add_subdirectory(action)      # L3
add_subdirectory(node)        # L4
add_subdirectory(package)     # L5
add_subdirectory(launch)      # L5

# 사용자(예제 코드)는 이것 하나만 링크하면 된다 (rclcpp 대응)
add_library(mini_ros2 INTERFACE)
target_link_libraries(mini_ros2 INTERFACE mini_ros2::node)
add_library(mini_ros2::mini_ros2 ALIAS mini_ros2)

mini_ros2_print_modules()