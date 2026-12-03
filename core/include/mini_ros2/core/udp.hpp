/*
POSIX UDP 소켓의 얇은 wrapper (non-blocking)
- 유니캐스트: 특정 상대 한 명에게 보낸다. (DATA 패킷 - 실제 메시지)
- 멀티캐스트: 그룹에 가입한 모두에게 보낸다. (ANNOUNCE / BYE 패킷 - Discovery)

Q. 왜 Discovery는 멀티캐스트, 데이터는 유니캐스트인가?
A. 노드가 처음 켜졌을 때는 다른 노드가 어디(IP, 포트)에 있는지 모름.
주소를 모르니 유니캐스트로는 보낼 수 없음.
그래서 모두가 미리 약속한 멀티캐스트 그룹 주소 하나(239.255.0.2:7650)에 "나 여기 있음!" 외침.
그룹에 가입된 모든 노드가 이걸 듣고, 그 안에 적힌 각자의 유니캐스트 주소를 기억함.

그 다음 실제 메시지는 그 주소로 필요한 상대에게만 유니캐스트로 보냄.
데이터를 멀티캐스트를 보내면, 그 토픽을 구독하지 않는 노드도 모든 패킷을 받아서 버려야 함.
*/

#pragma once  // 한 번의 컴파일 안에서 여러번 include되어도 한번만 읽게 함

#include <cstddef>  // std::size_t
#include <cstdint>  // uint32_t, uint16_t, uint8_t
#include <string>   // std::string
#include <vector>   // std::vector

namespace mini_ros2
{
// IPv4 주소 + 포트. DDS/RTPS 에서는 이것을 "Locator"라고 부름
// 값은 모두 host byte order로 저장하고, 소켓 함수에 넘길 때만 network byte order로 바꿈.

struct Locator
{
  uint32_t addr = 0;
  uint16_t port = 0;

  std::string to_string() const;  // 127.0.0.1:7650
  bool operator==(const Locator& o) const
  {
    return addr == o.addr && port == o.port;
  }
  bool operator!=(const Locator& o) const
  {
    return !(*this == o);
  }
};

// "127.0.0.1" 같은 문자열과 포트로 Locator 생성. 형식이 틀리면 예외
Locator make_locator(const std::string& ip, uint16_t port);

class UdpSocket
{
public:
  UdpSocket() = default;  // 기본 생성자를 컴파일러가 만듦 (멤버 기본값이 적용된 빈 소켓 생성)
  ~UdpSocket();           // 소멸자, 객체가 사라질 때 자동으로 호출됨

  // 소켓(파일 디스크립터)은 하나의 객체만 소유해야 한다. → 복사 금지, 이동만 허용
  /*
  RAII(Resource Acquisition Is Initialization) / 복사 금지 / 이동 허용
  - RAII: 생성할 때 자원을 얻고 소멸자에게 자동으로 반납
    - 소켓은 운영체제 자원. socket()을 부르면 운영체제가 정수 번호(파일 디스크립터, fd)를 하나 주고, 다 쓰면 close(fd)로
  돌려줌. 안 돌려주면, 자원 새는 현상(leak), 두 번 돌려주면 다른 곳에서 쓰는 fd를 닫아버리는 사고 발생.
    - RAII는 close()를 깜박할 수 없음. 예외가 나서 함수를 중간에 빠져나가도 소멸자는 반드시 호출


  - 복사 금지: 복사 허용 시 두 객체가 같은 fd 번호를 가짐
    - 복사를 하면 원래 객체를 close()했을 때, 복사한 객체는 closed 한 객체를 사용하다가 소멸할 때 또 close를 호출 해
  이중 반납이 됨.
    - '= delete'는 '이 함수는 존재하지 않는다'고 선언하는 문법. 누가 복사하려고 하면 컴파일 에러로 사전에 막음.


  - 이동 허용: 함수가 소켓을 만들어서 돌려주려면 객체를 옮길 수 있어야 함 (ex. bind_unicast()).
  이동은 소유권을 넘겨주고 원래 객체를 비우는 것, fd가 한 곳에 남는다.
    - UdpSocket&& : rvalue 참조. '곧 사라질 객체' 또는 'std::move'로 넘겨준 객체를 받는다
    - noexcept: '이 함수는 예외를 던지지 않는다.'약속. 'std::vector<UdpSocket>'처럼 컨테이너가 크기를 늘릴 때, 이동이
  noexcept이어야 이동을 사용. 아니면 복사를 시도하는데, 복사는 금지되어 있어 컴파일이 안됨.


  */
  UdpSocket(const UdpSocket&) = delete;
  UdpSocket& operator=(const UdpSocket&) = delete;
  UdpSocket(UdpSocket&& other) noexcept;
  UdpSocket& operator=(UdpSocket&& other) noexcept;

  // 0.0.0.0:<port>에 바인드, port=0이면 운영체제가 빈 포트를 골라 준다.
  // static 멤버 함수로 객체 없이 UdpSocket::bind_unicast()로 호출함
  /*
  생성자 대신 정적 함수인 이유
  - 생성자는 이름이 하나뿐이라, 유니캐스트용과 멀티캐스트용 구분 어려움
  - 무슨 소켓인지 명시적으롱 알 수 있게 한 것

  port = 0 기본값인 이유
  - 포트 0으로 바인드하면 운영체제가 비어 있는 포트를 골라줌.
  - 데이터 소켓은 노드마다 달라야 하니, 직접 고르는 것보다 운영체제에게 맡기는 안전
  */
  static UdpSocket bind_unicast(uint16_t port = 0);

  // 멀티캐스트 그룹에 가입한 소켓. 같은 포트를 여러 프로세스가 함께 쓸 수 있다.
  // localhost_only = true 이면 루프백 인터페이스로만 주고 받는다.
  static UdpSocket bind_multicast(const std::string& group, uint16_t port, bool localhost_only);

  // 송수신 - 성공하면 true
  /*
  send_to: 함수 오버로딩으로 인자 타입이 달라도 같은 이름 쓸 수 있게
  const void* data: 어떤 타입이든 상관없는 메모리 주소

  bool 반환과 예외 구분 기준
  - 2가지 실패 상황
    1. 받을 데이터가 없음, 전송 실패: false 반환 - 정상적으로 자주 일어나는 일. 호출한 쪽이 그냥 다음으로 넘어가면 됨.
    2. 소켓 생성 실패, 바인드 실패, 잘못된 IP 문자열: 예외 - 프로그램이 계속 진행할 수 없는 일. 보통 설정 오류

  recv_from()이 '데이터 없음'마다 예외를 던지면, Executor가 초당 수천 번 예외를 잡아야 함. 예외는 드물게 일어나는 진짜
  문제에만 사용.
  */
  bool send_to(const Locator& to, const void* data, std::size_t size) const;
  bool send_to(const Locator& to, const std::vector<uint8_t>& data) const
  {
    return send_to(to, data.data(), data.size());
  }

  // 데이터그램 하나를 받는다. 받을 것이 없으면 기다리지 않고 false
  bool recv_from(std::vector<uint8_t>& buf, Locator& from) const;

  // Executor가 poll()에 넘기려면 fd 번호가 필요해서 공개
  int fd() const
  {
    return fd_;
  }

  // 이동된 뒤의 빈 객체인지 확인용.
  // 운영체제는 fd를 0이상으로 주기 때문에, -1이면 '없음'의미
  bool valid() const
  {
    return fd_ >= 0;
  }
  uint16_t local_port() const;

  // fd를 받는 생성자는 바깥에서 사용 못하게 함.
  // 아무 정수나 넣어서 소켓을 만들면 RAII에 맞지 않음.
  // 오직 bind_unicast() 같은 정적 함수만 이 생성자 사용
private:
  explicit UdpSocket(int fd) : fd_(fd)
  {
  }
  int fd_ = -1;
};

}  // namespace mini_ros2