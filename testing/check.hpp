// 의존성 없는 초간단 테스트 매크로
#pragma once
#include <cstdio>

inline int g_failures = 0;   // 실패 횟수 (C++17 inline 변수)

// 조건이 거짓이면 파일:줄 번호와 조건식을 출력하고 실패 횟수 증가
#define CHECK(cond)                                                          \
  do {                                                                       \
    if (!(cond)) {                                                           \
      std::fprintf(stderr, "  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      ++g_failures;                                                          \
    }                                                                        \
  } while (0)

// 식을 실행했을 때 예외가 나야 통과
#define CHECK_THROWS(expr)                                                         \
  do {                                                                             \
    bool thrown_ = false;                                                          \
    try { (void)(expr); } catch (...) { thrown_ = true; }                          \
    if (!thrown_) {                                                                \
      std::fprintf(stderr, "  FAIL %s:%d: expected throw: %s\n", __FILE__, __LINE__, #expr); \
      ++g_failures;                                                                \
    }                                                                              \
  } while (0)

// 테스트 함수 하나 실행
#define RUN(test)                                \
  do {                                           \
    std::fprintf(stderr, "[ RUN ] %s\n", #test); \
    test();                                      \
  } while (0)

// main 마지막에: 실패가 있으면 1을 반환 → ctest 가 실패로 판단
#define TEST_MAIN_END()                                                    \
  std::fprintf(stderr, g_failures ? "FAILED (%d)\n" : "OK\n", g_failures); \
  return g_failures ? 1 : 0