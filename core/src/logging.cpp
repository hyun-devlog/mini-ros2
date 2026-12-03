#include "mini_ros2/core/logging.hpp"

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

namespace mini_ros2
{

namespace
{

LogLevel level_from_env()
{
  const char* e = std::getenv("MINI_ROS2_LOG_LEVEL");
  if (!e)
    return LogLevel::Info;
  if (!std::strcmp(e, "debug"))
    return LogLevel::Debug;
  if (!std::strcmp(e, "warn"))
    return LogLevel::Warn;
  if (!std::strcmp(e, "error"))
    return LogLevel::Error;
  return LogLevel::Info;
}

std::atomic<LogLevel> g_level{ level_from_env() };

std::mutex g_mutex;  // 여러 스레드의 로그가 한 줄 안에서 섞이지 않도록
LogSink g_sink;      // 비어 있으면 stderr

void write_stderr(LogLevel level, const std::string& name, const std::string& text)
{
  static const bool color = ::isatty(STDERR_FILENO);
  static const char* colors[] = { "\033[32m", "", "\033[33m", "\033[31m" };  // debug 초록, warn 노랑, error 빨강
  const char* on = color ? colors[static_cast<int>(level)] : "";
  const char* off = (color && on[0]) ? "\033[0m" : "";

  double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  std::fprintf(stderr, "%s[%s] [%.6f] [%s]: %s%s\n", on, to_string(level), now, name.c_str(), text.c_str(), off);
}

}  // namespace

const char* to_string(LogLevel level)
{
  switch (level)
  {
    case LogLevel::Debug:
      return "DEBUG";
    case LogLevel::Info:
      return "INFO";
    case LogLevel::Warn:
      return "WARN";
    case LogLevel::Error:
      return "ERROR";
  }
  return "?";
}

LogLevel log_level()
{
  return g_level.load();
}
void set_log_level(LogLevel level)
{
  g_level.store(level);
}

void set_log_sink(LogSink sink)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_sink = std::move(sink);
}

void Logger::emit(LogLevel level, const std::string& name, const std::string& text)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_sink)
  {
    g_sink(level, name, text);
  }
  else
  {
    write_stderr(level, name, text);
  }
}

}  // namespace mini_ros2