# MINI-ROS2

> C++17과 POSIX 소켓을 기반으로 ROS 2의 핵심 아키텍처 및 내부 동작 원리를 직접 구현하는 프로젝트

---

## 프로젝트 개요

ROS 2는 분산 시스템을 구성하는 데 필요한 다양한 기능을 추상화하여 제공합니다.
- **Discovery**: 분산 환경에서 노드 및 통신 엔드포인트 자동 탐색 
- **Transport / Matching**: 토픽 이름과 메시지 타입을 기반으로 프로세스 간 통신 수행
- **IDL Code Generation / Serialization**: 메시지 정의 파일 기반 타입 생성 및 직렬화
- **Executor**: 이벤트 감지 및 실행 가능한 콜백 스케줄링

---

## 개발 원칙 

- ROS 2의 대체 구현이 아닌, 내부 아키텍처와 동작 원리에 대한 이해를 목적으로 합니다.
- 외부 라이브러리 없이 C++17과 POSIX 소켓을 기반으로 구현하며, 빌드 단계의 코드 생성에 한해 Python 3를 사용합니다.
- 계층별 책임과 의존 관계를 명확하게 정의하여 모듈 간 결합도를 최소화합니다. 
- 각 모듈의 README.md에 설계 의도, 구현 방식 및 실제 ROS 2와의 차이를 문서화합니다.

--- 

## Architecture

### ROS 2 Architecture

실제 ROS 2는 사용자 API부터 네트워크 통신까지 각 계층의 역할을 분리하고, 미들웨어 추상화를 통해 다양한 DDS 구현체를 지원합니다.

<p align="center">
  <img src="media/ros2_architecture.png" alt="ROS 2 Architecture" width="400">
</p>

### mini-ros2 Architecture

mini-ros2는 ROS 2의 핵심 기능을 역할에 따라 분리하고, L0부터 L5까지 계층형 아키텍처로 구성합니다.

![mini-ros2-architecture](media/mini_ros2_architecture.png)

모든 모듈의 의존성은 상위 계층에서 하위 계층으로만 형성되도록 제한합니다.

cmake/MiniRos2Module.cmake에 정의된 모듈 등록 함수를 통해 CMake 구성(Configure) 단계에서 의존 모듈의 등록 여부와 계층 간 의존성 규칙을 검증합니다. 이를 통해 잘못된 의존 관계를 컴파일 이전에 감지합니다.

#### Architecture Mapping

| ROS 2 | 주요 역할 | mini-ros2 | 설계 및 구현 차이 |
|---|---|---|---|
| `rclcpp` / `rclpy` | 언어별 사용자 API | `node`, `topic`, `service`, `action` | ROS 2의 주요 API 구조를 참고하여 구현 |
| `rcl` | 언어 독립적 공통 로직 | `node`, `core` | C++ 단일 언어 지원에 따라 별도 계층 생략 | 
| `rmw` | 미들웨어 추상화 | 미구현 | 단일 미들웨어 구조로 구성 |
| DDS 구현체 | Discovery, QoS, 신뢰성 보장 | `core` | 핵심 통신 메커니즘을 중심으로 단순화 |
| RTPS | 프로토폴 | `core`의 자체 프로토콜 | 세 가지 패킷 유형으로 단순화 | 
| `rosidl` | `.msg`, `.srv`, `.action` 코드 생성 | `interface` | 코드 생성 구조를 참고하며 일부 문법 지원 | 
| `ament_cmake` + `colcon` | 패키지 빌드 및 관리 | `package` | 단일 프로젝트 범위와 빌드 지원 |
| `launch` / `launch_ros` | 노드 실행 및 프로세스 관리 | `launch` | 주요 프로세스 관리 기능 중심으로 구현 | 
| `ros2cli` | 명령줄 인터페이스 | package의 `mros2` | 주요 CLI 명령어 지원 |

---

## Design Scope

실제 ROS 2의 핵심 설계 원칙을 유지하되, 내부 동작 원리에 대한 이해와 구현 복잡도를 고려하여 일부 기능을 단순화하거나 구현 범위에서 제외합니다. 

### 핵심 설계 원칙 

다음 항목은 실제 ROS 2의 설계 개념과 동작 원리를 기반으로 구현합니다.
- **CDR Serialization**: 데이터 정렬, 문자열 및 배열의 직렬화 규칙을 적용하여 지원 범위 내에서 동일한 데이터 표현 형식을 구현합니다. 
- **Message Definition and Code Generation**: `.msg`문법과 `std_msgs::msg::String`, `#include <std_msgs/msg/string.hpp>` 등의 타입 및 헤더 구조를 유지합니다.
- **Decentralized Discovery**: 중앙 관리 서버 없이 멀티캐스트를 기반으로 통신 참여자를 탐색합니다.
- **Endpoint Matching**: 토픽 이름과 메시지 타입을 기반으로 통신 가능 여부를 판단합니다.
- **Service and Action Composition**: Service는 요청·응답을 위한 두 개의 통신 채널로 구성하고, Action은 세 개의 Service와 두 개의 Topic으로 구성합니다. 
- **Executor**: 소켓 이벤트와 타이머를 통합 관리하고, 실행 가능한 콜백을 처리합니다.
- **Network Isolation**: Domain ID 및 localhost 전용 통신 모드를 통해 통신 범위를 분리합니다.

### Simplified Implementation

| 항목 | ROS 2 (DDS 기반) | mini-ros2 |
|---|---|---|
| Discovery | SPDP(Participant Discovery) 및 SEDP(Endpoint Discovery) 기반의 단계별 탐색 | 단일 Discovery 패킷으로 통합 |
| 엔드포인트 식별 | GUID 기반 식별 | 토픽 이름 문자열 기반 식별 | 
| QoS | 다양한 통신 품질 정책 지원 | Reliability, History, Durability 중심으로 구현 |
| 대용량 메시지 전송 | 메시지 분할 및 재조립 지원 | 단일 UDP 데이터그램 범위로 제한 |
| 동일 호스트 내 통신 | 구현체에 따라 공유 메모리 전송 지원 | UDP 기반 통신으로 제한 |

### Out of Scope

다음 기능은 현재 개발 범위에서 제외합니다.

- `rcl` / `rmw` 계층 : 다중 언어 지원 및 미들웨어 교체를 위한 추상화 계층입니다. 본 프로젝트에서는 C++ 단일 언어와 단일 미들웨어를 사용하므로 별도로 구성하지 않습니다. 향후 `core`의 전송 인터페이스를 추상화하여 확장할 수 있습니다.
- Security (SROS2): 통신 인증, 암호화 및 접근 제어
- Logging (rosout): 분산 환경의 로그 수집 및 전달
- rosbag: 메시지 기록 및 재생 
- tf: 좌표계 간 변환 정보 관리

---

## Directory Structure 

| 디렉터리 | 계층 | 주요 역할 |
|---|---|---|
| `interface/` | L0 | 메시지 정의, 코드 생성, CDR 직렬화 및 역직렬화 |
| `core/` | L1 | UDP 전송, 프로토폴, Discovery, Executor |
| `topic/` | L2 | Publisher, Subscription, QoS | 
| `service/` | L2 | Service, Client 기반 요청·응답 통신 |
| `action/` | L3 | ActionServer, ActionClient |
| `node/` | L4 | Node, Timer, Parameter 및 사용자 API |
| `package/` | L5 | 패키지 빌드 규칙 및 mros2 CLI |
| `launch/` | L5 | 다중 노드 실행 및 프로세스 종료 관리 |
| `cmake/` | - | 모듈 등록 및 계층 간 의존성 검증 |

### Module Layers

![Module Layers](media/mini_ros2_module_layers.png)


### Module Structure

각 모듈은 디렉터리 구조를 따르며, 공개 인터페이스와 내부 구현, 테스트 코드를 분리하여 관리합니다.

```text
<module>/
|- CMakeLists.txt               # 모듈 계층 및 의존성 정의 
|- README.md                    # 모듈 설계, 구현 방식 및 실제 ROS 2와의 비교 
|- include/mini_ros2/<module>/  # 외부에 공개되는 헤더 파일 
|- src/                         # 모듈의 내부 구현 코드 
|_ tests/                       # 모듈의 기능 및 동작 검증 코드
```

각 모듈은 `mini_ros2_add_module()` 함수를 통해 등록합니다.

```cmake
mini_ros2_add_module(
    <module>
    LAYER <layer>
    DEPENDS <dependencies>
)
```

구현 소스 파일의 존재 여부에 따라 정적 라이브러리(STATIC) 또는 헤더 전용(Header-only) 라이브러리로 구성합니다.

---

## Build

### Prerequisites

- C++17 호환 컴파일러
- CMake
- Python 3
- POSIX 소켓을 지원하는 운영체제 

### Environment Setup 

#### macOS

```bash
xcode-select --install
brew install cmake
```

#### Ubuntu

```bash
sudo apt install cmake build-essential python3
```

### Build Instructions

```bash
cmake -S . -B build
cmake --build build
```

CMake 구성 단계에서 각 모듈의 등록 정보와 계층 간 의존 관계를 검증하고, 전체 모듈의 구성 정보를 출력합니다. 

```text
-- mini_ros2 modules:
--  [L0] interface (header-only) -> -
--  [L1] core (header-only) -> interface
--  [L2] topic (header-only) -> core
--  ...
```

이를 통해 빌드 이전에 모듈 구성 상태와 의존 관계를 확인할 수 있습니다.

---

## References

- [ROS 2 Design](https://design.ros2.org/)
- [ROS 2 Documentation](https://docs.ros.org/)
- [OMG DDS-RTPS Specification](https://www.omg.org/spec/DDSI-RTPS/)
- [`rclcpp`, `rcl`, `rmw`, `rosidl` 소스 코드](https://github.com/ros2)