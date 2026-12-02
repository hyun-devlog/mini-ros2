# topic

> Layer 2 · 의존 모듈: core
>
> 메시지 타입 기반의 비동기 단방향 통신을 지원하는 Publisher<T>와 Subscription<T>, 통신 품질 정책(QoS)을 제공하는 모듈입니다.

---

## Responsibility

topic은 이름으로 식별되는 논리적 통신 채널을 기반으로 타입 안전한 메시지 발행 및 구독 기능을 제공하는 계층입니다.

- **Publisher**: 메시지 직렬화 및 core의 Participant를 통한 데이터 전송 요청 
- **Subscription**: 수신 데이터의 역직렬화 및 등록된 사용자 콜백 실행 
- **Topic Name Mapping**: ROS 토픽 이름을 core에서 사용하는 엔드포인트 이름으로 변환 (/chatter → rt/chatter)
- **QoS**: 신뢰성(Reliability), 이력(History), 지속성(Durability), 정책 정의 및 Publisher와 Subscription 간 정책 호환성 판단 

topic은 상위 계층의 Node에 의존하지 않습니다. Publisher와 Subscription은 Participant와 이름 해석이 완료된 토픽 이름을 기반으로 생성합니다. 네임스페이스 및 리매핑을 통한 이름 해석과 사용자용 생성 API는 상위 계층인 node에서 담당합니다.

동일 계층의 service 모듈과는 상호 의존하지 않으며, 두 모듈은 core에서 제공하는 공통 통신 기능을 독립적으로 사용합니다.

--- 

## ROS 2 Mapping

### ROS 2 Topic Mapping 

ROS 2에서 publish() 호출은 클라이언트 라이브러리와 미들웨어 추상화 계층을 거쳐 DDS Datawriter에서 전달됩니다. 

수신 측에서는 DDS DataReader가 수신한 메시지를 History Cache에 보관합니다. Executor는 메시지의 수신 가능 상태를 확인한 후 rcl_tack() 및 rmw_take()를 통해 메시지를 획득하고, 등록된 Subscription 콜백을 실행합니다. 




