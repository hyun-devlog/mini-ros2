// msggen.py 가 생성한 메시지 타입 검증
#include <geometry_msgs/msg/point.hpp>
#include <geometry_msgs/msg/twist.hpp>
#include <geometry_msgs/msg/vector3.hpp>
#include <std_msgs/msg/empty.hpp>
#include <std_msgs/msg/string.hpp>
#include <test_msgs/msg/all_types.hpp>

#include <cstring>

#include "check.hpp"

using namespace mini_ros2;

void string_matches_wire_format()
{
  std_msgs::msg::String s;
  s.data = "hi";
  std::vector<uint8_t> expected = { 0x00, 0x01, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 'h', 'i', 0x00 };
  CHECK(serialize_message(s) == expected);
}

void type_names()
{
  CHECK(std::strcmp(std_msgs::msg::String::type_name, "std_msgs/msg/String") == 0);
  CHECK(std::strcmp(geometry_msgs::msg::Twist::type_name, "geometry_msgs/msg/Twist") == 0);
}

// 필드가 같아도 타입 이름이 다르면 해시가 다르다
void type_hash_distinguishes_types()
{
  CHECK(geometry_msgs::msg::Vector3::type_hash != geometry_msgs::msg::Point::type_hash);
  CHECK(std_msgs::msg::String::type_hash != std_msgs::msg::Empty::type_hash);
}

void nested_roundtrip()
{
  geometry_msgs::msg::Twist t;
  t.linear.x = 1.0;
  t.angular.z = -0.5;
  auto bytes = serialize_message(t);
  CHECK(bytes.size() == 4 + 6 * 8);  // 헤더 + double 6개
  CHECK(deserialize_message<geometry_msgs::msg::Twist>(bytes) == t);
}

// 빈 메시지도 1바이트를 쓴다
void empty_message()
{
  auto bytes = serialize_message(std_msgs::msg::Empty{});
  CHECK(bytes.size() == 4 + 1);
  CHECK(deserialize_message<std_msgs::msg::Empty>(bytes) == std_msgs::msg::Empty{});
}

void defaults_and_constants()
{
  test_msgs::msg::AllTypes m;
  CHECK(m.flag == true);
  CHECK(m.small == 7);
  CHECK(m.medium == -3);
  CHECK(m.ratio == 0.5f);
  CHECK(m.name == "mini");
  CHECK(m.fixed[0] == 1 && m.fixed[2] == 3);
  CHECK(test_msgs::msg::AllTypes::MAX_COUNT == 100);
  CHECK(std::strcmp(test_msgs::msg::AllTypes::GREETING, "hello") == 0);
}

void all_types_roundtrip()
{
  test_msgs::msg::AllTypes m;
  m.count = 123456;
  m.big = -9876543210LL;
  m.precise = 3.14159265358979;
  m.bytes = { 1, 2, 3, 255 };
  m.values = { 1.5, -2.5 };
  m.tags = { "a", "", "longer tag" };
  m.bounded = { 9, 8 };
  m.position.x = 1;
  m.path.resize(3);
  m.path[2].z = 42;

  auto bytes = serialize_message(m);
  CHECK(deserialize_message<test_msgs::msg::AllTypes>(bytes) == m);
}

int main()
{
  RUN(string_matches_wire_format);
  RUN(type_names);
  RUN(type_hash_distinguishes_types);
  RUN(nested_roundtrip);
  RUN(empty_message);
  RUN(defaults_and_constants);
  RUN(all_types_roundtrip);
  TEST_MAIN_END();
}