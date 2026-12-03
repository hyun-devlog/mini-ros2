#include "mini_ros2/core/context.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <csignal>
#include <stdexcept>

namespace mini_ros2
{

namespace
{

std::atomic<bool> g_running{ false };
int g_pipe[2] = { -1, -1 };  // [0]: 읽는 쪽(Executor 가 poll), [1]: 쓰는 쪽(신호 핸들러, shutdown)

static_assert(std::atomic<bool>::is_always_lock_free, "signal handler needs a lock-free flag");

void make_pipe()
{
  if (g_pipe[0] >= 0)
    return;  // 이미 만들었으면 재사용
  if (::pipe(g_pipe) != 0)
    throw std::runtime_error("init: pipe() failed");
  for (int fd : g_pipe)
  {
    ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) | O_NONBLOCK);  // 가득 차거나 비어 있어도 멈추지 않게
    ::fcntl(fd, F_SETFD, FD_CLOEXEC);                         // 자식 프로세스에 물려주지 않게
  }
}

void wake()
{
  char byte = 1;
  [[maybe_unused]] ssize_t n = ::write(g_pipe[1], &byte, 1);  // 실패(가득 참)해도 이미 깨울 바이트가 있으니 무시
}

void drain()
{
  char buf[64];
  while (::read(g_pipe[0], buf, sizeof(buf)) > 0)
  {
  }
}

// 신호 핸들러 안에서는 "async-signal-safe" 한 함수만 호출할 수 있다.
// (printf, malloc, mutex, 로그 출력 금지) → 원자적 플래그 변경과 write() 만 한다.
void on_signal(int)
{
  int saved_errno = errno;  // write() 가 errno 를 바꿀 수 있으므로, 중단된 코드를 위해 보존
  g_running.store(false);
  wake();
  errno = saved_errno;
}

}  // namespace

void init(int, char**)
{
  make_pipe();
  drain();  // 이전 실행에서 남은 깨우기 바이트 제거
  g_running.store(true);

  struct sigaction sa{};
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sa.sa_flags = 0;  // SA_RESTART 를 쓰지 않는다: 대기 중이던 poll() 이 EINTR 로 바로 돌아오게
  ::sigaction(SIGINT, &sa, nullptr);
  ::sigaction(SIGTERM, &sa, nullptr);
}

bool ok()
{
  return g_running.load();
}

void shutdown()
{
  g_running.store(false);
  if (g_pipe[1] >= 0)
    wake();
}

int interrupt_fd()
{
  return g_pipe[0];
}

}  // namespace mini_ros2