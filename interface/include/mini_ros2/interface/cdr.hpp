/*
CDR 규칙 4가지

1. 맨 앞 4바이트는 Encapsulation Header: 00 01 00 00 (CDR, Little Endian)
2. 정렬(Alignment): N 바이트 타입은 N의 배수 위치에 사용. 부족한 만큼 0으로 채우기. 위치는 헤더 바로 뒤를 0으로 놓고
세기.
3. string: uint32 길이 (널 문자 포함) → 글자들 → \0
4. sequence(T[]): uint32 원소 개수 → 원소들. array(T[N])는 개수 없이 원소만 사용.

헤더 뒤 기준:    0  1  2  3  4  5  6  7     8 ... 15
            [01][00 00 00 00 00 00 00][double 8바이트]
            uint8   패딩 7바이트         8의 배수 위치에서 시작
*/

// CDR (Common Data Representation) 직렬화
// ROS 2 / DDS가 사용하는 CDR Little Endian 규칙 단순화 구현

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <vector>

namespace mini_ros2
{

namespace detail
{
// T가 std::vector 인가? 를 컴파일 타임에 판별하는 trait
template <typename T>
struct is_vector : std::false_type
{
};
template <typename T, typename A>
struct is_vector<std::vector<T, A>> : std::true_type
{
};

// T가 std::array 인가?
template <typename T>
struct is_std_array : std::false_type
{
};
template <typename T, std::size_t N>
struct is_std_array<std::array<T, N>> : std::true_type
{
};
}  // namespace detail

class CdrWriter
{
public:
  explicit CdrWriter(bool with_encapsulation = true)
  {
    if (with_encapsulation)
    {
      const uint8_t header[4] = { 0x00, 0x01, 0x00, 0x00 };  // CDR, Little Endian
      buf_.insert(buf_.end(), header, header + 4);
      origin_ = 4;  // 정렬 기준점은 헤더 바로 뒤
    }
  }

  // 모든 타입을 이 함수 하나로 처리
  // if constexpr는 컴파일 타임 분기, 해당하지 않는 분기는 컴파일 되지 않음
  template <typename T>
  void write(const T& v)
  {
    if constexpr (std::is_same_v<T, bool>)
    {
      buf_.push_back(v ? 1 : 0);
    }
    else if constexpr (std::is_arithmetic_v<T>)
    {  // 정수, float, double
      align(sizeof(T));
      append(&v, sizeof(T));  // 호스트가 Little Endian이라고 가정 (x86, ARM)
    }
    else if constexpr (std::is_same_v<T, std::string>)
    {
      write(static_cast<uint32_t>(v.size() + 1));  // 널 문자 포함 길이
      append(v.data(), v.size());
      buf_.push_back(0);
    }
    else if constexpr (detail::is_vector<T>::value)
    {
      write(static_cast<uint32_t>(v.size()));  // 원소 개수
      for (const auto& e : v)
        write(e);
    }
    else if constexpr (detail::is_std_array<T>::value)
    {
      for (const auto& e : v)
        write(e);  // 고정 길이라 개수를 쓰지 않는다.
    }
    else
    {
      // 위의 어느 것도 아니면 "메시지 타입"으로 보고, 직렬화를 메시지에게 맡긴다.
      v.cdr_serialize(*this);
    }
  }

  const std::vector<uint8_t>& data() const
  {
    return buf_;
  }
  std::vector<uint8_t> take()
  {
    return std::move(buf_);
  }

private:
  void align(std::size_t n)
  {
    std::size_t pos = buf_.size() - origin_;
    std::size_t pad = (n - pos % n) % n;
    buf_.insert(buf_.end(), pad, 0);
  }

  void append(const void* p, std::size_t n)
  {
    const auto* b = static_cast<const uint8_t*>(p);
    buf_.insert(buf_.end(), b, b + n);
  }

  std::vector<uint8_t> buf_;
  std::size_t origin_ = 0;
};

// 메시지 하나를 바이트 배열로
template <typename Msg>
std::vector<uint8_t> serialize_message(const Msg& msg)
{
  CdrWriter w;
  w.write(msg);
  return w.take();
}
}  // namespace mini_ros2
