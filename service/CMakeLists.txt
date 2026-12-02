# [L2] service : Service<T> / Client<T>, 요청-응답 짝 맞추기
#   의존: core   (topic 과 같은 층 → topic 을 include 하지 않는다)
mini_ros2_add_module(service LAYER 2 DEPENDS core)