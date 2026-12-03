#include <mini_ros2/core/logging.hpp>

#include <vector>

#include "check.hpp"

using namespace mini_ros2;

struct Captured
{
  LogLevel level;
  std::string name;
  std::string text;
};

std::vector<Captured> g_logs;

void capture()
{
  g_logs.clear();
  set_log_sink([](LogLevel level, const std::string& name, const std::string& text) {
    g_logs.push_back({ level, name, text });
  });
}

void formats_arguments()
{
  capture();
  set_log_level(LogLevel::Info);
  Logger log("talker");
  log.info("count=", 3, ", pi=", 3.5, ", ok=", true);
  CHECK(g_logs.size() == 1);
  CHECK(g_logs[0].name == "talker");
  CHECK(g_logs[0].text == "count=3, pi=3.5, ok=1");
  CHECK(g_logs[0].level == LogLevel::Info);
}

void filters_by_level()
{
  capture();
  set_log_level(LogLevel::Warn);
  Logger log("node");
  log.debug("d");
  log.info("i");
  log.warn("w");
  log.error("e");
  CHECK(g_logs.size() == 2);
  CHECK(g_logs[0].text == "w" && g_logs[1].text == "e");
}

// 걸러지는 로그는 인자를 문자열로 만들지도 않아야 한다
struct Expensive
{
  static inline int printed = 0;
};
std::ostream& operator<<(std::ostream& os, const Expensive&)
{
  ++Expensive::printed;
  return os << "expensive";
}

void filtered_logs_do_no_work()
{
  capture();
  set_log_level(LogLevel::Info);
  Logger("node").debug(Expensive{});
  CHECK(Expensive::printed == 0);
  Logger("node").info(Expensive{});
  CHECK(Expensive::printed == 1);
}

void default_sink_prints()
{
  set_log_sink(nullptr);  // 기본 출력(stderr)으로 복구
  set_log_level(LogLevel::Debug);
  Logger log("demo");
  log.debug("debug line");
  log.info("info line");
  log.warn("warn line");
  log.error("error line");  // 눈으로 확인: 4줄이 형식에 맞게 출력되는지
}

int main()
{
  RUN(formats_arguments);
  RUN(filters_by_level);
  RUN(filtered_logs_do_no_work);
  RUN(default_sink_prints);
  TEST_MAIN_END();
}