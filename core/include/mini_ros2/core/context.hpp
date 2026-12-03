// 프로세스 단위의 실행 상태 관리 (ROS 2 의 rclcpp::init / ok / shutdown 에 해당)
//
//   int main(int argc, char** argv) {
//     mini_ros2::init(argc, argv);     // Ctrl+C(SIGINT), SIGTERM 핸들러 설치
//     while (mini_ros2::ok()) { ... }  // Ctrl+C 를 누르면 false
//   }
#pragma once

namespace mini_ros2
{

// 실행 상태를 "동작 중" 으로 만들고, SIGINT / SIGTERM 핸들러를 설치
// 여러 번 호출 가능 (테스트에서 상태를 되돌릴 때 사용).
void init(int argc = 0, char** argv = nullptr);

// shutdown() 이 호출되거나 신호를 받기 전까지 true
bool ok();

// 실행 상태를 "종료" 로 바꾸고, 대기 중인 Executor 를 깨우기
void shutdown();

// 종료 요청이 오면 읽을 수 있게 되는 파일 디스크립터.
// Executor 가 poll() 로 소켓과 함께 기다리다가, Ctrl+C 를 누르는 즉시 깨어남
int interrupt_fd();

}  // namespace mini_ros2