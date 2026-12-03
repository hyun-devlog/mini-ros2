#include "mini_ros2/core/udp.hpp"

#include <arpa/inet.h>   // inet_pton, inet_ntop, htonl, htons, ntohl, ntohs
#include <fcntl.h>       // fcntl, O_NONBLOCK, FD_CLOEXEC
#include <netinet/in.h>  // sockaddr_in, INADDR_ANY, IP_ADD_MEMBERSHIP, ip_mreq
#include <sys/socket.h>  // socket, bind, sendto, recvfrom, setsockopt - POSIX용으로 이 코드는 Window에서 컴파일 안됨
#include <unistd.h>      // close

#include <cerrno>     // errno
#include <cstring>    // std::strerror
#include <stdexcept>  // std::runtime_error, std::invalid_argument

// namespace - 이 .cpp 파일 안에서만 보이는 영역
namespace
{
// constexpr - 컴파일할 때 값이 정해지는 상수, #define보다 타입이 분명해서 안전함.
// k 접두사 - 상수 표시
constexpr int kSocketBufferSize = 4 * 1024 * 1024;  // 4MB
// 65536: UDP 데이터 그램 최대 크기 64kB(이보다 큰 패킷은 존재 불가), 받는 버퍼를 이 크기로 잡으면 누락 없음
constexpr std::size_t kMaxDatagram = 65536;

/*
- [[noreturn]] : 이 함수는 절대 정상적으롣 돌아오지 않음(항상 예외를 던짐)이라고 컴파일러에게 알림.
이렇게 하면, fail() 다음 줄에 return이 없어도 컴파일러가 경고하지 않음.
- errno: 시스템 함수가 실패하면 실패 이유를 담아 두는 전역 변수.
- std::strerror(errno): 그 번호를 사람이 읽을 수 있는 문장으로 바꾸기
*/
[[noreturn]] void fail(const std::string& what)
{
  throw std::runtime_error("udp: " + what + ": " + std::strerror(errno));
}

// 모든 소켓의 공통 준비
int make_socket()
{
  // ::socket 앞쪽 :: '전역 이름 공간의 socket'이라는 의미. 같은 이름이 생기더라도 운영체제 함수를 부른다는 걸 명시
  // AF_INET : IPv4 / SOCK_DGRAM : 데이터그램, 즉 UDP (cf. TCP: SOCK_STREAM)
  int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
  // 실패하면, -1 반환해서 fd < 0으로 검사
  if (fd < 0)
    fail("socket");

  // fcntl은 fd의 속성을 읽고(F_GETFL) 쓰는 (F_SETFL) 함수
  // 읽고 → 비트 OR → 쓰기
  // O_NONBLOCK: 받을 데이터가 없으면 기다리지 않고 바로 돌아오게 함
  // FD_CLOEXEC: 나중에 launch 모듈이 자식 프로세스를 실행 할 때, 이 소켓을 물려주지 않게 함. 물려주면 자식이 부모의
  // 포트를 계속 붙잡고 있음.
  ::fcntl(fd, F_SETFL, ::fcntl(fd, F_GETFL) | O_NONBLOCK);
  ::fcntl(fd, F_SETFD, FD_CLOEXEC);

  /*
  setsockopt(fd, 계층, 옵션 이름, 값의 주소, 값의 크기)
  - 값을 주소와 크기로 넘기는 이유는 옵션마다 값의 타입이 달라서 C 함수가 공통으로 받을 방법이기 때문
  - SO_SNDBUF: 송신 버퍼 / SO_RCVBUF: 수신 버퍼 (UDP는 버퍼가 가득차면 버림)
  */
  ::setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &kSocketBufferSize, sizeof(kSocketBufferSize));
  ::setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &kSocketBufferSize, sizeof(kSocketBufferSize));
  return fd;
}

/*
to_sockaddr: Locator를 운영체제 형식으로
- sockaddr_in sa{} : 뒤의 {}가 모든 필드를 0으로 초기화. 운영체제 구조체에는 우리가 체우지 않는 숨은 필드(패딩 등)가
있어서, 0으로 비워두지 않으면 쓰레기 값 때문에 이상하게 동작할 수 있음.
- htonl = host to network long (32 비트), htons = host to network short (16 비트)

따로 함수로 만든 이유
- 소켓 앞에서 변환하기 위한 규칙을 한 곳에 모으기 위해서
*/
sockaddr_in to_sockaddr(const Locator& l)
{
  sockaddr_in sa{};
  sa.sin_family = AF_INET;
  sa.sin_addr.s_addr = htonl(l.addr);
  sa.sin_port = htons(l.port);
  return sa;
}

/*
bind_any: 포트에 바인드
- 바인드: 이 소켓은 이 포트로 오는 패킷을 받겠다고 운영체제에 등록
- INADDR_ANY(=0.0.0.0): 모든 네트워크 인터페이스(Wi-Fi, 유선, 루프백)에서 받겠다라는 뜻

reinterpret_cast<sockaddr*>(&sa) 가 필요한 이유
- 소켓 API는 IPv4(sockaddr_in), IPv6(sockaddr_in6), 로컬 소켓 등 여러 주소 형식을 하나의 함수로 처리
- 함수는 공통 주소 형식인 sockaddr*를 받고, 실제 형식은 sin_family 필드 (AF_INET)로 구분
- C++에서는 서로 관계없는 포인터 타입끼리 바꾸려면 reinterpret_cast를 사용해야 함
- 이 메모리를 다른 타입으로 해석하라는 C++에서 가장 위험한 형번환
- 소켓 API 처럼 꼭 필요한 곳에서만 사용

cf) static_cast
static_cast: 숫자 타입 간 변환처럼 안전한 변환
reinterpret_cast: 메모리를 다른 타입으로 재해석
*/
void bind_any(int fd, uint16_t port)
{
  sockaddr_in sa{};
  sa.sin_family = AF_INET;
  sa.sin_addr.s_addr = htonl(INADDR_ANY);
  sa.sin_port = htons(port);
  if (::bind(fd, reinterpret_cast<sockaddr*>(&sa), sizeof(sa)) < 0)
  {
    // 실패하면 close(fd)를 먼저하는 이유는 이 시점의 fd는 아직 UdpSocket에 들어가지 않은 정수이기 때문
    // RAII 적용되기 전, 예외 던지기 전에 직접 닫아야 자원 새는 것을 방지
    ::close(fd);
    fail("bind port: " + std::to_string(port));
  }
}

}  // namespace