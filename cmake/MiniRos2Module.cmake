# mini_ros2_add_module(<name> LAYER <n> [DEPENDS <modules...>])
#   폴더 하나를 모듈 하나(타깃 mini_ros2_<name>, 별칭 mini_ros2::<name>)로 등록한다.
#   규칙: DEPENDS 에는 자기보다 낮은 LAYER 의 모듈만 적을 수 있다.

function(mini_ros2_add_module name)
  # ★ LAYER 는 값 하나, DEPENDS 는 여러 개
    cmake_parse_arguments(M "" "LAYER" "DEPENDS;TEST_DEPENDS" ${ARGN})

  # ★ LAYER 필수
  if(NOT DEFINED M_LAYER)
    message(FATAL_ERROR "mini_ros2_add_module(${name}): LAYER 를 지정하세요")
  endif()

  # ★ 의존 방향 검사
  foreach(dep IN LISTS M_DEPENDS)
    get_property(dep_layer GLOBAL PROPERTY MINI_ROS2_LAYER_${dep})

    if("${dep_layer}" STREQUAL "")
      message(FATAL_ERROR
        "[${name}] '${dep}' 에 의존하지만, '${dep}' 는 아직 등록되지 않았습니다.\n"
        "  → 오타인지, 최상위 CMakeLists.txt 의 add_subdirectory 순서(아래 층 먼저)를 확인하세요.")
    endif()

    if(NOT dep_layer LESS M_LAYER)
      message(FATAL_ERROR
        "[${name}] (L${M_LAYER}) 는 '${dep}' (L${dep_layer}) 에 의존할 수 없습니다.\n"
        "  → 의존은 항상 아래 층으로만. 공통 코드가 필요하면 더 아래 층(core 등)으로 내리세요.")
    endif()
  endforeach()

  # ★ 검사를 통과한 뒤에 자기 층을 등록 (그래야 자기 자신에 의존하는 실수도 잡힌다)
  set_property(GLOBAL PROPERTY MINI_ROS2_LAYER_${name} ${M_LAYER})
  set_property(GLOBAL APPEND PROPERTY MINI_ROS2_MODULES ${name})

  # --- 이하 0-1 과 동일 ---
  set(target mini_ros2_${name})
  file(GLOB_RECURSE srcs CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)

  if(srcs)
    add_library(${target} STATIC ${srcs})
    set(scope PUBLIC)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  else()
    add_library(${target} INTERFACE)
    set(scope INTERFACE)
  endif()

  add_library(mini_ros2::${name} ALIAS ${target})
  target_compile_features(${target} ${scope} cxx_std_17)
  target_include_directories(${target} ${scope} ${CMAKE_CURRENT_SOURCE_DIR}/include)

  foreach(dep IN LISTS M_DEPENDS)
    target_link_libraries(${target} ${scope} mini_ros2::${dep})
  endforeach()

  # ★ 출력용으로 의존 목록도 저장 (개별 message 는 지우고 마지막에 표로 출력)
  set_property(GLOBAL PROPERTY MINI_ROS2_DEPENDS_${name} "${M_DEPENDS}")

  # --- 실행 파일: app/*.cpp ----------------------------------------------------
  file(GLOB apps CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/app/*.cpp)
  foreach(app IN LISTS apps)
    get_filename_component(exe ${app} NAME_WE)   # 경로와 확장자를 뗀 이름
    add_executable(${exe} ${app})
    target_link_libraries(${exe} PRIVATE ${target})
    target_compile_options(${exe} PRIVATE -Wall -Wextra -Wpedantic)
  endforeach()

  # --- 테스트: tests/test_*.cpp --------------------------------------------------
  if(MINI_ROS2_BUILD_TESTS)
    file(GLOB tests CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_*.cpp)
    foreach(t IN LISTS tests)
      get_filename_component(tn ${t} NAME_WE)
      set(exe ${name}_${tn})                     # 예: interface_test_smoke
      add_executable(${exe} ${t})
      target_link_libraries(${exe} PRIVATE ${target} ${M_TEST_DEPENDS})
      target_include_directories(${exe} PRIVATE ${PROJECT_SOURCE_DIR}/testing)
      target_compile_options(${exe} PRIVATE -Wall -Wextra -Wpedantic)

      add_test(NAME ${name}.${tn} COMMAND ${exe}) # ctest 에 보이는 이름: interface.test_smoke
      set_tests_properties(${name}.${tn} PROPERTIES
        TIMEOUT 30 # 네트워크 테스트가 멈춰도 30초 뒤 실패로 처리
        ENVIRONMENT "MINI_ROS2_DOMAIN_ID=42")
    endforeach()
  endif()
endfunction()


# ★ 등록된 모듈과 의존 관계를 표로 출력
function(mini_ros2_print_modules)
  get_property(mods GLOBAL PROPERTY MINI_ROS2_MODULES)
  message(STATUS "mini_ros2 modules:")
  foreach(name IN LISTS mods)
    get_property(layer GLOBAL PROPERTY MINI_ROS2_LAYER_${name})
    get_property(deps  GLOBAL PROPERTY MINI_ROS2_DEPENDS_${name})
    get_target_property(type mini_ros2_${name} TYPE)
    if(type STREQUAL "INTERFACE_LIBRARY")
      set(kind "header-only")
    else()
      set(kind "static")
    endif()
    if(NOT deps)
      set(deps "-")
    endif()
    string(REPLACE ";" ", " deps "${deps}")
    message(STATUS "  [L${layer}] ${name} (${kind}) -> ${deps}")
  endforeach()
endfunction()