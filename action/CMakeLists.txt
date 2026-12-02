# [L3] action : ActionServer<T> / ActionClient<T>
#   의존: topic, service
#   ROS2 action = 서비스 3개(send_goal, cancel_goal, get_result) + 토픽 2개(feedback, status)
mini_ros2_add_module(action LAYER 3 DEPENDS topic service)