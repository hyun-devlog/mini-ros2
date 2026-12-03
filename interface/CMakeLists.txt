# [L0] interface : .msg → C++ 코드 생성, CDR 직렬화
#   의존: 없음 (가장 아래 층)

include(cmake/MiniRos2Interfaces.cmake)

# --- 기본 메시지 패키지: interface/msgs/<pkg>/msg/*.msg ---------------------------
file(GLOB_RECURSE MINI_ROS2_STD_MSG_FILES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/msgs/*.msg)
# 다른 모듈에서 기본 메시지를 참조하는 메시지를 만들 때 쓰도록 전역으로 공개
set(MINI_ROS2_STD_MSG_FILES ${MINI_ROS2_STD_MSG_FILES} CACHE INTERNAL "")

mini_ros2_add_interfaces(mini_ros2_std_interfaces ${MINI_ROS2_STD_MSG_FILES})
add_library(mini_ros2::std_interfaces ALIAS mini_ros2_std_interfaces)

# --- 테스트 전용 메시지 (기본 메시지를 참조하므로 함께 넘긴다) --------------------
if(MINI_ROS2_BUILD_TESTS)
  file(GLOB_RECURSE test_msg_files CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/msgs/*.msg)
  mini_ros2_add_interfaces(mini_ros2_test_interfaces
    ${test_msg_files} ${MINI_ROS2_STD_MSG_FILES})
endif()

mini_ros2_add_module(interface LAYER 0
  TEST_DEPENDS mini_ros2_test_interfaces)