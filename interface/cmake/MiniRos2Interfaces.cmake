# mini_ros2_add_interfaces(<target> <.msg files...>)
#   ROS 2 의 rosidl_generate_interfaces()에 해당
#   .msg 파일로 C++ 헤더를 생성하고, 그 헤더를 쓰는 INTERFACE 타깃 <target> 을 만듦
#
#   주의: 다른 패키지의 메시지를 참조한다면 그 .msg 파일도 함께 넘겨야 한다. (msggen.py 가 정의를 알아야 한다.)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# 이 파일이 있는 위치를 기준으로 생성기 경로를 고정한다
set(MINI_ROS2_MSGGEN ${CMAKE_CURRENT_LIST_DIR}/../tools/msggen.py)

function(mini_ros2_add_interfaces target)
  set(msg_files ${ARGN})
  if(NOT msg_files)
    message(FATAL_ERROR "mini_ros2_add_interfaces(${target}): .msg 파일을 하나 이상 지정하세요")
  endif()

  set(out_dir ${CMAKE_CURRENT_BINARY_DIR}/${target}_generated)
  set(stamp   ${out_dir}/.stamp)

  # 1) 생성 규칙: .msg 나 생성기가 바뀌면 msggen.py 를 다시 실행한다
  add_custom_command(
    OUTPUT ${stamp}
    COMMAND ${Python3_EXECUTABLE} ${MINI_ROS2_MSGGEN} --out ${out_dir} --stamp ${stamp} ${msg_files}
    DEPENDS ${msg_files} ${MINI_ROS2_MSGGEN}
    COMMENT "Generating mini_ros2 interfaces: ${target}"
    VERBATIM)

  # 2) 생성 규칙을 실행시키는 타깃 (ALL: 아무도 링크하지 않아도 항상 생성)
  add_custom_target(${target}_gen ALL DEPENDS ${stamp})

  # 3) 사용자가 링크할 타깃: 생성된 헤더 경로 + interface 모듈(cdr.hpp)
  add_library(${target} INTERFACE)
  add_dependencies(${target} ${target}_gen)
  target_include_directories(${target} INTERFACE ${out_dir})
  target_link_libraries(${target} INTERFACE mini_ros2::interface)
endfunction()