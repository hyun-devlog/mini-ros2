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
};

void string_bytes()
{
  auto b = serialize_message(FakeString{ "hi" });
  std::vector<uint8_t> expected = {
    0x00, 0x01, 0x00, 0x00,  // Encapsulation Header
    0x03, 0x00, 0x00, 0x00,  // 길이 3 ("hi" + '\0)
    'h',  'i',  0x00,        // 문자열 + 종료 문자
  };
  CHECK(b == expected);
}

// uint8 다음 double은 8의 배수 위치로 밀려나야 함
void alignment_padding()
{
  CdrWriter w;
  w.write(uint8_t{ 1 });   // 위치 0
  w.write(double{ 2.0 });  // 위치 8 (패딩 7바이트)

  std::vector<uint8_t> expected = {
    0x00, 0x01, 0x00, 0x00,                          // header
    0x01,                                            // uint8
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,        // padding 7
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x40,  // 2.0 (Little Endian)
  };
  CHECK(w.data() == expected);
}

// 정렬 기준은 헤더 뒤: 헤더 없이 써도 같은 패딩이 들어가야 함
void alignment_origin()
{
  CdrWriter with_header;
  with_header.write(uint8_t{ 1 });
  with_header.write(uint32_t{ 7 });

  CdrWriter without_header(false);
  without_header.write(uint8_t{ 1 });
  without_header.write(uint32_t{ 7 });

  CHECK(with_header.data().size() - 4 == without_header.data().size());
}

void sequence_has_count()
{
  CdrWriter w;
  w.write(std::vector<int32_t>{ 7, 8 });
  CHECK(w.data().size() == 4 + 4 + 4 * 2);  // 헤더 + 개수 + 원소 2개
  CHECK(w.data()[4] == 2);                  // 개수 = 2
  CHECK(w.data()[8] == 7);
}

void fixed_array_has_no_count()
{
  CdrWriter w;
  w.write(std::array<int32_t, 2>{ 7, 8 });
  CHECK(w.data().size() == 4 + 4 * 2);  // 개수 없이 원소만
  CHECK(w.data()[4] == 7);
}

void bool_is_one_byte()
{
  CdrWriter w;
  w.write(true);
  w.write(false);
  CHECK(w.data().size() == 4 + 2);
  CHECK(w.data()[4] == 1 && w.data()[5] == 0);
}

int main()
{
  RUN(string_bytes);
  RUN(alignment_padding);
  RUN(alignment_origin);
  RUN(sequence_has_count);
  RUN(fixed_array_has_no_count);
  RUN(bool_is_one_byte);
  TEST_MAIN_END();
}