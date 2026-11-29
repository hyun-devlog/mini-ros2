# interface

> Layer 0 · 의존 모듈: 없음 
> 
> 메시지 정의 파일(`.msg`, `.srv`, `.action`)을 기반으로 C++ 타입을 생성하고, CDR(Common Data Representation) 기반의 직렬화 및 역직렬화 기능을 제공하는 모듈입니다.

---

## Responsibility 

`interface`는 mini-ros2의 최하위 계층으로, 메시지의 데이터 구조 정의, 타입 생성 및 바이너리 데이터 변환을 담당합니다.

- **Message Parsing and Code Generation**: 메시지 정의 파일 파싱 및 C++ 타입 생성
- **Serialization and Deserialization**: CDR 기반 바이너리 데이터 변환 
- **Type Identification**: 메시지 타입 이름 및 타입 해시 제공

네트워크 통신, 노드 관리 및 토픽 처리 로직은 본 모듈의 책임 범위에 포함하지 않습니다.

생성된 메시지 코드는 interface에서 제공하는 헤더를 기반으로 구성하며, `core`, `topic`등 상위 계층에 대한 의존성을 갖지 않습니다. 이를 통해 데이터 표현 계층의 독립성을 유지합니다.

---

## ROS 2 Mapping 

### ROS 2 Interface Architecture

![ROS 2 Interface Architecture](../media/ros2_interface_architecture.png)

ROS 2는 메시지 정의 파일을 OMG IDL(Interface Definition Language) 기반의 중간 표현으로 변환 후, 언어별 타입과 미들웨어별 타입 지원 코드를 생성합니다.


### mini-ros2 Interface Architecture 

![Mini ROS 2 Interface Architecture](../media/mini_ros2_interface_architecture.png)

mini-ros2는 IDL 중간 표현을 생략하고, Python 기반 코드 생성기를 통해 메시지 정의 파일을 직접 파싱합니다. 

생성된 C++ 타입은 메시지별 직렬화 함수와 타입 식별 정보를 포함하며, 공통 CDR 처리 로직은 CdrWriter와 CdrReader에서 제공합니다.


### Component Mapping 

| ROS 2 | 주요 역할 | mini-ros2 |
|---|---|---|
| `rosidl_adapter` | 메시지 정의 파일의 IDL 변환 | 별도 변환 과정 없이 직접 파싱 |
| `rosidl_generator_cpp` | C++ 메시지 타입 생성 | `tools/msggen.py` |
| `rosidl_typesupport_fastrtps_cpp` | CDR 직렬화 및 역직렬화 코드 생성 | `cdr_serialize()` / `cdr_deserialize()` |
| Fast-CDR | CDR 인코딩 및 디코딩 | `CdrWriter` / `CdrReader` |
| `rosidl_typesupport_introspection_cpp` | 런타임 메시지 타입 정보 제공 | 현재 구현 범위에서 제외 | 
| Type Description / Type Hash | 메시지 타입 정의 및 식별 | `type_name` / `type_hash` |
| `rosidl_generate_interfaces()` | CMake 기반 인터페이스 코드 생성 | `mini_ros2_add_interfaces()` | 

---

## Design

### CDR Serialization

CDR은 서로 다른 시스템 간에 데이터를 일관된 바이너리 형식으로 표현하기 위한 데이터 직렬화 규격입니다.

mini-ros2는 DDS에서 사용하는 CDR 데이터 표현 방식을 참고하여 Little Endian 기반의 직렬화 및 역직렬화 기능을 구현합니다.

#### Serialization Rules

| 항목 | 직렬화 규칙 |
|---|---|
| Encapsulation Header | 메시지 시작 위치에 4바이트 헤더 `00 01 00 00` 기록 |
| Byte Order | Little Endian 방식으로 다중 바이트 데이터 표현 |
| Alignment | 기본 타입의 정렬 요구사항에 따라 패딩 삽입. 정렬 기준점은 Encapsulation Header 직후 |
| string | 널 문자를 포함한 uint32 길이 정보, 문자열 데이터, 종료 문자(\0) 순서로 기록
| T[] (Sequence) | uint32 원소 개수와 각 원소를 순차적으로 기록 |
| T[N] (Fixed-size Array) | 별도의 길이 정보 없이 N개의 원소를 순차적으로 기록 |
| Nested Message | 메시지 정의에 명시된 필드 순서에 따라 재귀적으로 직렬화 |

패딩 바이트는 mini-ros2 구현에서 0x00으로 초기화합니다.

#### Serialization Example 

다음은 std_msgs::msg::String 메시지에 문자열 "hi"를 저장한 경우의 CDR 직렬화 예시입니다.

```cpp
std_msgs::msg::String msg;
msg.data = "hi";
```

```text
00 01 00 00 | 03 00 00 00 | 68 69 00
```

| Offset | Size | Hexadecimal | Description |
|---|---|---|---|
| 0-3 | 4 bytes | 00 01 00 00 | CDR Encapsulation Header |
| 4-7 | 4 bytes | 03 00 00 00 | 문자열 길이: 3 (널 문자 포함) |
| 8-9 | 2 bytes | 68 69 | 문자열 데이터: "hi" |
| 10 | 1 byte | 00 | 문자열 종료 문자 |

전체 직렬화 데이터의 크기는 11바이트이며, 추가적인 후행 패딩이 없는 경우를 기준으로 합니다.

### Type Mapping

메시지 정의 파일의 데이터 타입은 다음과 같은 C++ 타입으로 변환합니다.

| Message Type | C++ Type |
|---|---|
| `bool` | `bool` |
| `byte`, `char`, `uint8` | `uint8_t` |
| `int8` | `int8_t` |
| `int16` | `int16_t` |
| `int32` | `int32_t` |
| `int64` | `int64_t` |
| `uint16` | `uint16_t` |
| `uint32` | `uint32_t` |
| `uint64` | `uint64_t` |
| `float32` | `float` |
| `float64` | `double` |
| `string` | `std::string` |
| `T[]` | `std::vector<T>` |
| `T[<=N]` | `std::vector<T>` |
| `T[N]` | `std::array<T, N>` |
| `pkg/Type` | `pkg::msg::Type` |

상한이 지정된 문자열 및 가변 길이 배열은 일반 C++ 컨테이너로 변환하며, 길이 제한 검증은 현재 구현 범위에서 제외합니다.

### Code Generation Rules

생성 코드의 파일 경로, 네임 스페이스 및 타입 식별자 구조는 실제 ROS 2의 인터페이스 구성 방식을 참고하여 정의합니다.

| 항목 | 생성 규칙 | 예시 |
|---|---|---|
| 메시지 정의 경로 | `<pkg>/msg/<Name>.msg` | `std_msgs/msg/String.msg` |
| 생성 헤더 경로 | `<pkg>/msg/<name_snake>.hpp` | `std_msgs/msg/string.hpp` |
| C++ 타입 이름 | `<pkg>::msg::<Name>` | `std_msgs::msg::String` |
| 타입 이름 식별자 | `type_name` 정적 멤버 | `std_msgs/msg/String` |
| 타입 해시 식별자 | `type_hash` 정적 멤버 | 메시지 정의 기반 해시 |


### Type Identification

메시지 타입 식별을 위해 다음 두 가지 정보를 제공합니다.

- **Type Name**: 패키지 이름, 인터페이스 유형 및 메시지 이름을 포함하는 문자열 식별자
- **Type Hash**: 정규화된 메시지 정의 텍스트에 SHA-256을 적용한 후, 결과의 앞 8바이트를 사용하는 식별자 

타입 해시는 메시지 정의의 차이를 식별하기 위한 mini-ros2 자체 규칙이며, 실제 ROS 2의 RIHS01 타입 해시와 직접적인 호환성을 보장하지 않습니다.

---

## Comparison with ROS 2

### Shared Design Principles

실제 ROS 2의 인터페이스 계층에서 사용하는 다음 설계 원칙을 기반으로 구현합니다.

- CDR 기반 데이터 정렬 및 문자열·배열 표현 방식
- `.msg` 기본 문법 지원: 필드, 배열, 중첩 타입, 기본값 및 상수 
- 생성 헤더의 경로 및 C++ 네임스페이스 구조 
- 빌드 단계에서 메시지 타입별 직렬화 코드 생성 
- CMake 기반 인터페이스 정의 등록 및 코드 생성 자동화

### Simplified Implementation 

| 항목 | ROS 2 | mini-ros2|
|---|---|---|
| Intermediate Representation | `.idl` 기반 중간 표현 사용 | 메시지 정의 파일 직접 파싱 |
| Bounded Types | 상한 정보 유지 및 타입별 제한 처리 | 일반 std::string, std::vector 사용 |
| Type Hash | 타입 설명 기반 SHA-256 해시 (RIHS01) | 정규화된 정의 텍스트 기반 SHA-256의 앞 8바이트 |
| Generated Files | 구조체, 타입 특성, 빌더 등 역할별 헤더 생성 | 메시지당 단일 헤더 생성 |
| Code Generator | EmPy 기반 템플릿 코드 생성 | Python 문자열 조합 기반 코드 생성 | 

### Out of Scope

다음은 현재 구현 범위에서 제외합니다.
- **Introspection Type Support**: 런타임에서 메시지의 필드 이름, 데이터 타입 및 구조 정보를 조회하는 기능입니다. 향후 `mros2 topic echo` 구현 시 확장 과제로 다룹니다. 
- **Wide String**: `wstring` 기반 문자열 타입 지원 
- **IDL Input**: `.idl` 파일의 직접 입력 및 파싱 
- **Multiple Type Support**: 다양한 미들웨어 및 타입 지원 구현체 선택 
- **Bounded Type Validation**: 문자열 및 가변 길이 배열의 상한 검증

---

## Directory Structure

```text
interface/
|- CMakeLists.txt               # interface 모듈 등록 및 빌드 구성 
|- README.md
|- cmake/
|   |_MiniRos2Interfaces.cmake  # mini_ros2_add_interfaces() 정의 및 코드 생성 자동화 
|- include/mini_ros2/interface/
|   |_cdr.hpp                   # CdrWriter, CdrReader 구현 
|- tools/
|   |_msggen.py                 # 메시지 정의 파일 파싱 및 C++ 코드 생성 
|- msgs/                        # 기본 메시지 인터페이스 정의
|   |- std_msgs/msg/            
|   |_ geometry_msgs/msg/       
|_ tests/                       # 직렬화, 역직렬화 및 코드 생성 기능 검증 
```
