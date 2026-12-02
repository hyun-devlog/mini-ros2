# [L4] node : 사용자가 쓰는 facade (create_publisher, create_service, timer, parameter ...)
#   의존: topic, service, action
mini_ros2_add_module(node LAYER 4 DEPENDS topic service action)