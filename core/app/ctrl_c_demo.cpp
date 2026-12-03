#include <mini_ros2/core/context.hpp>
#include <mini_ros2/core/logging.hpp>

#include <poll.h>

int main(int argc, char** argv)
{
  mini_ros2::init(argc, argv);
  mini_ros2::Logger log("demo");

  int tick = 0;
  while (mini_ros2::ok())
  {
    // 최대 5초 동안 잠든다. 단, interrupt_fd 에 데이터가 오면 즉시 깨어난다.
    pollfd p{ mini_ros2::interrupt_fd(), POLLIN, 0 };
    ::poll(&p, 1, 5000);
    log.info("woke up, tick ", tick++);
  }
  log.warn("shutting down");
}