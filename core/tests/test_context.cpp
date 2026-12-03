#include <mini_ros2/core/context.hpp>

#include <poll.h>

#include <csignal>

#include "check.hpp"

using namespace mini_ros2;

// fd 에 읽을 데이터가 있는지 기다리지 않고 확인
bool readable(int fd)
{
  pollfd p{ fd, POLLIN, 0 };
  return ::poll(&p, 1, 0) == 1 && (p.revents & POLLIN);
}

void init_then_shutdown()
{
  init();
  CHECK(ok());
  CHECK(!readable(interrupt_fd()));
  shutdown();
  CHECK(!ok());
  CHECK(readable(interrupt_fd()));  // 기다리던 Executor 가 깨어날 수 있어야 한다
}

void init_resets_state()
{
  init();
  shutdown();
  init();  // 다시 시작
  CHECK(ok());
  CHECK(!readable(interrupt_fd()));  // 지난번 깨우기 바이트가 남아 있으면 안 된다
}

// Ctrl+C 를 누른 것과 같은 상황
void sigint_stops()
{
  init();
  std::raise(SIGINT);
  CHECK(!ok());
  CHECK(readable(interrupt_fd()));
}

void sigterm_stops()
{
  init();
  std::raise(SIGTERM);
  CHECK(!ok());
}

int main()
{
  RUN(init_then_shutdown);
  RUN(init_resets_state);
  RUN(sigint_stops);
  RUN(sigterm_stops);
  TEST_MAIN_END();
}