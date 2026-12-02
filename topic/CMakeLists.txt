# [L2] topic : Publisher<T> / Subscription<T> / QoS
#   의존: core
#   주의: Node 를 알면 안 된다. Publisher 는 core 의 Participant 만 받아서 만든다.
mini_ros2_add_module(topic LAYER 2 DEPENDS core)