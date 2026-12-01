# core

> Layer 1 · 의존 모듈: interface
>
> 프로세스 간 통신을 위한 UDP 전송, 와이어 프로토콜, Discovery 및 Executor를 제공하는 모듈입니다. ROS 2의 미들웨어 추상화 계층(rmw)과 DDS 구현체가 담당하는 주요 기능을 단순화하여 구현합니다.

## Responsibility

core는 네트워크 참여자 탐색, 데이터 송수신, 엔드포인트 매칭 및 이벤트 처리를 담당하는 통신 기반 계층입니다.

- **Transport**: UDP 유니캐스트 및 멀티캐스트 소켓의 생성, 관리 및 데이터 송수신
- **Wire Protocol**: 네트워크 패킷 형식 정의 및 인코딩·디코딩
- **Discovery**: 통신 참여자(Participant) 및 엔드포인트의 자동 탐색, 생존 상태 확인, 네트워크 그래프 관리
- **Matching**: 엔드포인트 이름과 타입 해시를 기반으로 통신 대상 결정
- **Execution**: 소켓 이벤트 및 타이머 대기, 실행 가능한 콜백 처리
- **Context**: 프로세스 단위의 초기화, 실행 상태 및 종료 신호 관리 (init, ok, shutdown)
- **Logging**: 노드 이름과 로그 수준을 포함한 로그 메시지 출력

core는 Publisher, Service, Node 등 상위 계층의 구성 요소에 의존하지 않습니다. 통신 처리에 필요한 엔드포인트 이름, 타입 정보 및 직렬화된 바이트 데이터를 기반으로 동작하며, 메시지의 의미와 상위 계층의 통신 방식에는 관여하지 않습니다.

이를 통해 통신 기반 계층과 상위 통신 추상화 계층 간의 의존성을 최소화합니다.

---

## ROS 2 Mapping

### ROS 2 Middleware Architecture

ROS 2의 클라이언트 라이브러리는 rmw 인터페이스를 통해 미들웨어에 접근합니다. DDS 기반 미들웨어 구현체는 RTPS 프로토콜을 사용하여 통신 참여자 및 엔드포인트를 탐색하고 데이터를 전송합니다. 

![middleware_architecture](../media/middleware_architecture.png)

### mini-ros2 Core Architecture

mini-ros2는 별도의 rmw 추상화 계층을 구성하지 않으며, core가 미들웨어의 주요 기능을 직접 수행하도록 설계합니다.

상위 계층은 Participant API를 통해 엔드포인트를 등록하고 데이터를 송수신합니다. Participant는 Discovery를 통해 통신 대상을 식별하고, UDP 소켓을 통해 데이터를 전송합니다.

![core_architecture](../media/core_architecture.png)

### Component Mapping

다음 표는 ROS 2의 주요 구성 요소와 mini-ros2에서 이에 대응하는 구성 요소를 기능적 관점에서 비교한 것입니다

| ROS 2 | 주요 역할 | mini-ros2 |
|---|---|---|
| rmw API | 미들웨어 접근을 위한 추상 인터페이스 제공 | 별도의 추상화 계층 없이 Participant API 제공 |
| DDS DomainParticipant | 도메인 참여 및 Discovery 관리 | Participant |
| DDS DataWriter / DataReader | 엔드포인트 단위의 데이터 송수신 | EndpointBase (상위 계층에서 상속) |
| RTPS SPDP / SEDP | 참여자 및 엔드포인트 탐색 | ANNOUNCE 패킷 |
| RTPS DATA | 사용자 데이터 전송 | DATA 패킷 |
| rcl_wait / DDS WaitSet | 이벤트 발생 대기 | poll() 기반 이벤트 대기 |
| rclcpp::Waitable | Executor에서 처리할 수 있는 대기 객체의 추상화 | Waitable |
| rcl_timer | 타이머 기반 실행 관리 | Timer |
| rclcpp::Executor | 실행 가능한 콜백의 스케줄링 및 실행 | SingleThreadedExecutor |
| rcl_context / rclcpp::init | 초기화 및 실행 상태 관리 | init(), ok(), shutdown() |
| rcutils logging | 로그 메시지 출력 | Logger |

--- 

## Design

### Wire Protocol

모든 패킷은 8바이트의 고정 길이 헤더와 CDR 방식으로 직렬화된 본문으로 구성합니다.

```text
| 'M' 'R' 'O' 'S' | version (1) | kind (1) | reserved (2) | CDR body ... |
```

헤더는 프로토콜 식별자(Magic Number), 프로토콜 버전, 패킷 유형 및 예약 필드로 구성합니다. 수신 측에서는 헤더를 검증하여 유효하지 않거나 지원하지 않는 패킷을 처리 대상에서 제외합니다.

| Kind | 전송 방식 | 용도 | 주요 필드 |
|---|---|---|---|
| ANNOUNCE | 멀티캐스트 | 참여자 및 엔드포인트 정보 전달 | GUID, 노드 이름, 데이터 포트, lease 시간, 엔드포인트 목록 |
| BYE | 멀티캐스트 | 참여자의 정상 종료 알림 | GUID |
| DATA | 유니캐스트 | 직렬화된 사용자 데이터 전달 | 송신자 GUID, 엔드포인트 이름, 시퀀스 번호, payload |

패킷 본문의 직렬화 및 역직렬화에는 interface 모듈에서 제공하는 CdrWriter와 CdrReader를 사용합니다.

### Discovery

Discovery는 중앙 서버 관리 없이 각 Participant가 네트워크 내의 다른 참여자와 엔드포인트를 자동으로 탐색할 수 있도록 설계합니다.

각 Participant는 멀티캐스트를 통해 자신의 정보를 전달하며, 수신한 정보를 기반으로 네트워크 그래프를 구성하고 갱신합니다.

![Discovery]()../media/discovery.png)

Discovery의 동작은 다음과 같습니다.
- 각 Participant는 자신의 참여자 정보와 엔드포인트 목록을 포함한 ANNOUNCE 패킷을 주기적으로 전송합니다.
- 엔드포인트가 새로 등록되면 ANNOUNCE 패킷을 즉시 전송하여 엔드포인트 매칭에 소요되는 시간을 단축합니다.
- 수신한 ANNOUNCE 패킷을 기반으로 참여자 및 엔드포인트 정보를 그래프에 등록하거나 갱신합니다.
- 원격 참여자의 IP 주소는 수신 패킷의 출발지 주소에서 획득하며, 데이터 포트는 ANNOUNCE 패킷에 명시된 값을 사용합니다.
- 지정된 lease 시간 동안 ANNOUNCE 패킷이 수신되지 않으면 해당 참여자가 통신에 참여하지 않는 것으로 판단하고 그래프에서 제거합니다.
- 정상 종료를 알리는 BYE 패킷을 수신하면 lease 시간 만료를 기다리지 않고 해당 참여자를 즉시 제거합니다.
- 자체적으로 전송한 ANNOUNCE 패킷도 수신하여 그래프에 등록합니다. 이를 통해 동일 프로세스 내 통신과 프로세스 간 통신에 동일한 매칭 및 전송 경로를 적용합니다.

### Configuration

| 설정 | 값 | 비고 |
|---|---|---|
| 멀티캐스트 그룹 | 239.255.0.2 | 일반적인 DDS Discovery 멀티캐스트 주소(239.255.0.1)와 구분 |
| Discovery 포트 | 7650 + Domain ID | DDS의 기본 Discovery 포트 산정 방식(7400 + 250 x Domain ID)과 구분 |
| Announce 주기 | 1초 | 참여자 정보의 주기적 갱신 |
| Lease 시간 | 3초 | 참여자의 생존 여부를 판단하기 위한 유효 시간 | 

### Matching and Transport 

데이터 전송 대상은 Discovery를 통해 구성된 네트워크 그래프를 기반으로 결정합니다. 엔드포인트 이름과 타입 해시를 매칭 조건으로 사용하여 호환되는 수신 엔드포인트에 데이터를 전달합니다.

데이터 송수신 절차는 다음과 같습니다.

1. 상위 계층에서 데이터 전송을 요청하면, 그래프에서 동일한 엔드포인트 이름과 타입 해시를 가진 수신 엔드포인트를 탐색합니다.
2. 엔드포인트 이름은 동일하지만 타입 해시가 일치하지 않는 경우 매칭 대상에서 제외하고, 해당 불일치에 대한 경고 로그를 한 차례 출력합니다.
3. 매칭된 참여자의 데이터 수신 주소로 DATA 패킷을 유니캐스트 전송합니다.
4. 수신 측 Participant는 DATA 패킷을 디코딩하고, 엔드포인트 이름이 일치하는 로컬 수신 엔드포인트에 payload를 전달합니다.

현재 데이터 전송은 Best-effort 방식으로 구현하며, 패킷 손실에 대한 재전송 및 수신 확인을 제공하지 않습니다. Discovery 및 엔드포인트 매칭이 완료되기 전에 전송을 요청한 데이터는 수신 측에 전달되지 않습니다.

수신 확인 및 재전송을 기반으로 하는 신뢰성 보장 메커니즘은 향후 QoS 구현 단계에서 추가할 예정입니다.

### Executor 

Executor는 소켓 이벤트와 타이머 이벤트를 통합하여 대기하고, 실행 조건을 충족한 콜백을 처리합니다. 

Executor는 Waitable 인터페이스에만 의존하며, Node, Publisher 등 상위 계층의 구체적인 타입에는 의존하지 않습니다. 이를 통해 이벤트 대기 및 실행 로직을 개별 통신 구성 요소와 분리합니다.

```cpp
using Clock = std::chrono::steady_clock;

class Waitable {
public:
    virtual ~Waitable() = default;

    virtual std::vector<int> fds() const = 0;             // 대기 대상 파일 디스크립터
    virtual Clock::time_point next_deadline() const = 0;  // 다음 시간 이벤트의 실행 시점
    virtual void on_readable(int fd) = 0;                 // 읽기 가능 이벤트 처리
    virtual void on_time(Clock::time_point now) = 0;      // 시간 이벤트 처리
};
```

spin_once()의 실행 절차는 다음과 같습니다.
1. 등록된 모든 Waitable의 next_deadline()을 조회하여 가장 가까운 시간 이벤트의 실행 시점을 결정합니다.
2. 각 Waitable의 fds()에서 반환한 파일 디스크립터를 수집하고, 가장 가까운 시간 이벤트의 실행 시점을 기준으로 poll()의 대기 시간을 설정합니다.
3. 읽기 가능 상태가 확인된 파일 디스크립터에 대해 해당 Waitable의 on_readable()을 호출합니다.
4. 실행 시점에 도달한 시간 이벤트에 대해 해당 Waitable의 on_time()을 호출합니다.

Participant와 Timer는 Waitable 인터페이스를 구현합니다. 상위 계층의 Node는 자신이 관리하는 Waitable 객체를 Executor에 등록하며, 실제 이벤트 대기 및 콜백 실행은 Executor에서 수행합니다.

현재 Executor는 단일 스레드 기반으로 동작하며, 등록된 이벤트와 콜백을 순차적으로 처리합니다.

### Network Isolation and Runtime Configuration

환경 변수를 통해 Discovery 범위, 네트워크 인터페이스 및 로그 출력 수준을 설정할 수 있도록 구성합니다.

| 환경 변수 | ROS 2 대응 | 동작 |
|---|---|---|
| MINI_ROS2_DOMAIN_ID | ROS_DOMAIN_ID | Domain ID에 따라 Discovery 포트를 변경하여 논리적 통신 범위 분리 |
| MINI_ROS2_LOCALHOST_ONLY | ROS_LOCALHOST_ONLY | 통신 범위를 로컬 호스트의 루프백 인터페이스로 제한 |
| MINI_ROS2_LOG_LEVEL | --log-level | 로그 출력 수준 설정(debug, info, warn, error) |

---

## Comparison with ROS 2

### Shared Design Principles

mini-ros2는 ROS 2의 미들웨어 및 실행 구조에서 다음과 같은 주요 설계 원칙을 적용합니다.

- 중앙 관리 서버에 의존하지 않는 멀티캐스트 기반의 분산형 Discovery 
- 주기적인 참여자 정보 전달과 lease 시간 기반의 생존 상태 관리 
- Discovery 단계와 사용자 데이터 전송 단계의 분리
- 엔드포인트 이름 및 타입 정보를 기반으로 하는 통신 대상 매칭 
- 소켓 이벤트와 타이머 이벤트를 단일 대기 메커니즘에서 처리하는 Executor 구조
- Domain ID를 기반으로 하는 논리적 통신 범위 분리

### Simplified Implementation

mini-ros2는 ROS 2 미들웨어의 핵심 동작 원리를 구현하는 것을 목적으로 하며, DDS 및 RTPS에서 제공하는 일부 기능과 프로토콜 구조를 단순화합니다.

| 항목 | ROS 2 (DDS 기반) | mini-ros2 |
|---|---|---|
| Discovery 단계 | SPDP(참여자 탐색)와 SEDP(엔드포인트 탐색)로 구분 | 단일 ANNOUNCE 패킷으로 통합 |
| Discovery 신뢰성 | SEDP에서 신뢰성 있는 전송 메커니즘 사용 | 주기적인 ANNOUNCE 전송을 통한 정보 갱신 |
| 엔드포인트 식별 | 16바이트 GUID(GuidPrefix + EntityId) | 참여자 GUID와 엔드포인트 이름 문자열 |
| 패킷 구조 | 하나의 RTPS 메시지에 복수의 Submessage 포함 가능 | 패킷당 하나의 메시지 유형 처리 |
| 참여자 관리 단위 | 동일 컨텍스트에 속한 여러 노드가 Participant 공유 | 노드당 하나의 Participant 할당 |
| 대기 메커니즘 | DDS WaitSet 및 Guard Condition | poll() 기반 이벤트 대기 |
| 대용량 메시지 처리 | DATA_FRAG를 통한 메시지 분할 전송 | 단일 UDP 데이터그램의 전송 기능 범위로 제한 |

> mini-ros2의 노드 단위 Participant 구성은 ROS 2 초기 배포판에서 사용한 구조와 유사합니다. 이후 ROS 2는 Discovery 트래픽 및 리소스 사용량을 줄이기 위해 동일 컨텍스트에 속한 노드가 Participant를 공유하고, 노드 관련 그래프 정보를 별도로 교환하는 구조를 도입했습니다.

### Out of Scope 

다음 기능은 현재 구현 범위에서 제외하며, 향후 확장 과제로 정의합니다.

- **rmw 추상화**: 미들웨어 구현체 교체를 지원하는 공통 인터페이스. 향후 전송 계층을 추상화하여 확장할 수 있습니다.
- **RTPS 호환성**: 표준 RTPS 프로토콜 구현을 통한 기존 DDS 구현체와의 상호 운용성 확보
- **공유 메모리 전송**: 동일 호스트 내 참여자 간 데이터 전송 성능 최적화
- **Static Peers / Discovery Server**: 멀티캐스트 사용이 제한된 네트워크 환경을 지원하기 위한 대체 Discovery 방식 
- **Multi-threaded Executor / Callback Group**: 다중 스레드 기반의 병렬 콜백 실행 및 실행 동시성 제어 

---

## Directory Structure 

```
core/
|- CMakeLists.txt
|- README.md 
|- include/mini_ros2/core/
|   |- logging.hpp              # Logger 및 로그 수준 관리 
|   |- context.hpp              # 초기화 및 실행 상태 관리 
|   |- udp.hpp                  # UdpSocket 및 Locator
|   |- protocol.hpp             # 와이어 프로토콜 정의 
|   |- endpoint.hpp             # 엔드포인트 기반 클래스 
|   |- participant.hpp          # Discovery, 그래프 관리 및 데이터 송수신 
|   |- waitable.hpp             # 이벤트 대기 객체의 추상 인터페이스 
|   |- timer.hpp                # 타이머 이벤트 관리 
|   |_ executor.hpp             # 단일 스레드 기반 Executor 
|
|- src/                         # 구성 요소별 구현
|_ tests/                       # 소켓, 프로토콜, Discovery 및 Executor 검증 

```

---

## References

- [ROS 2 Middleware Interface (rmw)](https://docs.ros.org/en/rolling/Concepts/Advanced/About-Middleware-Implementations.html)
- [ROS 2 Executors](https://docs.ros.org/en/rolling/Concepts/Intermediate/About-Executors.html)
- [ROS 2 Domain ID](https://docs.ros.org/en/rolling/Concepts/Intermediate/About-Domain-ID.html)
- [OMG DDS-RTPS Specification](https://www.omg.org/spec/DDSI-RTPS/)
