// 노드 이름과 로그 수준을 포함한 로그 출력 (ROS 2 의 RCLCPP_INFO 등에 해당)
//
//   mini_ros2::Logger log("talker");
//   log.info("Publishing: ", msg.data, " (count=", count, ")");
//   → [INFO] [1764750000.123456] [talker]: Publishing: hello (count=3)
//
// 출력 수준: 환경 변수 MINI_ROS2_LOG_LEVEL=debug|info|warn|error (기본 info)
#pragma once

#include <functional>
#include <sstream>
#include <string>
#include <utility>

namespace mini_ros2
{

enum class LogLevel
{
  Debug = 0,
  Info = 1,
  Warn = 2,
  Error = 3
};

const char* to_string(LogLevel level);

// 이 수준 미만의 로그는 출력하지 않는다
LogLevel log_level();
void set_log_level(LogLevel level);

// 로그가 실제로 출력되는 곳. 기본은 stderr. 테스트에서 가로채기 위해 바꿀 수 있다.
using LogSink = std::function<void(LogLevel, const std::string& name, const std::string& text)>;
void set_log_sink(LogSink sink);  // nullptr 을 넘기면 기본(stderr)으로 되돌린다

class Logger
{
public:
  explicit Logger(std::string name) : name_(std::move(name))
  {
  }

  template <typename... Args>
  void debug(Args&&... args) const
  {
    log(LogLevel::Debug, std::forward<Args>(args)...);
  }
  template <typename... Args>
  void info(Args&&... args) const
  {
    log(LogLevel::Info, std::forward<Args>(args)...);
  }
  template <typename... Args>
  void warn(Args&&... args) const
  {
    log(LogLevel::Warn, std::forward<Args>(args)...);
  }
  template <typename... Args>
  void error(Args&&... args) const
  {
    log(LogLevel::Error, std::forward<Args>(args)...);
  }

  const std::string& name() const
  {
    return name_;
  }

private:
  template <typename... Args>
  void log(LogLevel level, Args&&... args) const
  {
    if (level < log_level())
      return;  // 문자열을 만들기 전에 거른다 (debug 로그 비용 절약)
    std::ostringstream os;
    (os << ... << args);  // fold expression: os << a1 << a2 << ...
    emit(level, name_, os.str());
  }

  static void emit(LogLevel level, const std::string& name, const std::string& text);

  std::string name_;
};

}  // namespace mini_ros2