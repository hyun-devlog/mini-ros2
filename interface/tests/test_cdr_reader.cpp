#include <mini_ros2/interface/cdr.hpp>

#include "check.hpp"

using namespace mini_ros2;

struct FakeString
{
  std::string data;
  void cdr_serialize(CdrWriter& w) const
  {
    w.write(data);
  }
  void cdr_deserialize(CdrReader& r)
  {
    r.read(data);
  }
};

struct FakePoint
{
  double x = 0, y = 0;
  void cdr_serialize(CdrWriter& w) const
  {
    w.write(x);
    w.write(y);
  }
  void cdr_deserialize(CdrReader& r)
  {
    r.read(x);
    r.read(y);
  }
};

// 가능한 한 많은 타입과 정렬 상황을 섞은 메시지
struct FakeAll
{
  bool flag = false;
  uint8_t small = 0;
  int16_t medium = 0;
  double precise = 0;  // uint8, int16 다음이기 때문에 패딩 생김
  std::string name;
  std::vector<uint8_t> bytes;
  std::vector<std::string> tags;
  std::array<int32_t, 3> fixed{};
  FakePoint position;           // 중첩 메시지
  std::vector<FakePoint> path;  // 중첩 메시지의 배열
  std::vector<bool> bits;

  void cdr_serialize(CdrWriter& w) const
  {
    w.write(flag);
    w.write(small);
    w.write(medium);
    w.write(precise);
    w.write(name);
    w.write(bytes);
    w.write(tags);
    w.write(fixed);
    w.write(position);
    w.write(path);
    w.write(bits);
  }
  void cdr_deserialize(CdrReader& r)
  {
    r.read(flag);
    r.read(small);
    r.read(medium);
    r.read(precise);
    r.read(name);
    r.read(bytes);
    r.read(tags);
    r.read(fixed);
    r.read(position);
    r.read(path);
    r.read(bits);
  }
};

FakeAll make_sample()
{
  FakeAll m;
  m.flag = true;
  m.small = 7;
  m.medium = -3;
  m.precise = 3.14159265358979;
  m.name = "mini-ros2";
  m.bytes = { 1, 2, 3, 255 };
  m.tags = { "a", "", "longer tag" };
  m.fixed = { 1, 2, 3 };
  m.position = { 1.5, -2.5 };
  m.path = { { 0, 0 }, { 1, 1 }, { 2, 4 } };
  m.bits = { true, false, true };
  return m;
}

bool same(const FakeAll& a, const FakeAll& b)
{
  return a.flag == b.flag && a.small == b.small && a.medium == b.medium && a.precise == b.precise && a.name == b.name &&
         a.bytes == b.bytes && a.tags == b.tags && a.fixed == b.fixed && a.position.x == b.position.x &&
         a.position.y == b.position.y && a.path.size() == b.path.size() && a.path[2].y == b.path[2].y &&
         a.bits == b.bits;
}

// --- 정상 동작 ---------------------------------------------------------------

void string_roundtrip()
{
  auto bytes = serialize_message(FakeString{ "hi" });
  auto back = deserialize_message<FakeString>(bytes);
  CHECK(back.data == "hi");
}

void all_types_roundtrip()
{
  auto original = make_sample();
  auto bytes = serialize_message(original);
  auto back = deserialize_message<FakeAll>(bytes);
  CHECK(same(original, back));
}

void reads_exactly_to_the_end()
{
  auto bytes = serialize_message(make_sample());
  CdrReader r(bytes);
  FakeAll m;
  r.read(m);
  CHECK(r.remaining() == 0);  // 남는 바이트 없이 정확히 끝까지 읽었는지
}

// --- 잘못된 입력 ---------------------------------------------------------------

// 어디서 잘라도 예외가 나와야 함 (마지막 바이트까지 의미가 있으므로)
void every_truncation_throws()
{
  auto bytes = serialize_message(make_sample());
  for (std::size_t cut = 0; cut < bytes.size(); ++cut)
  {
    CHECK_THROWS(deserialize_message<FakeAll>(bytes.data(), cut));
  }
}

void rejects_big_endian_header()
{
  std::vector<uint8_t> bytes = { 0x00, 0x00, 0x00, 0x00 };  // 00 00 = Big Endian
  CHECK_THROWS(CdrReader(bytes));
}

void rejects_huge_sequence_count()
{
  std::vector<uint8_t> bytes = { 0x00, 0x01, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF };  // 원소 42억 개
  CdrReader r(bytes);
  std::vector<int32_t> v;
  CHECK_THROWS(r.read(v));
}

void rejects_string_without_terminator()
{
  std::vector<uint8_t> bytes = { 0x00, 0x01, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 'h', 'i' };  // '\0' 대신 'i'
  CdrReader r(bytes);
  std::string s;
  CHECK_THROWS(r.read(s));
}

int main()
{
  RUN(string_roundtrip);
  RUN(all_types_roundtrip);
  RUN(reads_exactly_to_the_end);
  RUN(every_truncation_throws);
  RUN(rejects_big_endian_header);
  RUN(rejects_huge_sequence_count);
  RUN(rejects_string_without_terminator);
  TEST_MAIN_END();
}