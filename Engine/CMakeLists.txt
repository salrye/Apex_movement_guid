cmake_minimum_required(VERSION 3.20)
project(MovePhys LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # VS Code 자동완성/오류 표시용

# 경고를 꼼꼼하게: 실수를 컴파일 단계에서 잡는다
function(movephys_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
  endif()
endfunction()

# 물리 엔진 라이브러리
add_library(movephys
  src/collision.cpp
  src/movement.cpp
)
target_include_directories(movephys PUBLIC include)
movephys_warnings(movephys)

# 콘솔 데모
add_executable(movephys_demo demo/main.cpp)
target_link_libraries(movephys_demo PRIVATE movephys)
movephys_warnings(movephys_demo)

# 그래픽 샌드박스 (raylib: 첫 구성 때 GitHub 에서 자동으로 내려받는다)
option(MOVEPHYS_BUILD_GAME "raylib 그래픽 샌드박스 빌드" ON)
if(MOVEPHYS_BUILD_GAME)
  include(FetchContent)
  set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
  # URL 다운로드 대신 git 사용: MinGW CMake 내장 curl 은 HTTPS 인증서 확인에 실패하는 환경이 있다
  FetchContent_Declare(raylib
    GIT_REPOSITORY https://github.com/raysan5/raylib.git
    GIT_TAG 5.5
    GIT_SHALLOW TRUE
    SYSTEM  # raylib 내부 경고는 우리 경고 설정에서 제외
  )
  FetchContent_MakeAvailable(raylib)

  add_executable(movephys_game game/main.cpp game/map.cpp game/moves.cpp game/trainer.cpp)
  target_link_libraries(movephys_game PRIVATE movephys raylib)
  movephys_warnings(movephys_game)
endif()

# 테스트
enable_testing()
# 기술 성공 판정(game/moves.cpp)은 raylib 와 무관하므로 테스트에도 넣는다
add_executable(movephys_tests tests/tests.cpp game/moves.cpp game/map.cpp game/trainer.cpp)
target_include_directories(movephys_tests PRIVATE game)
target_link_libraries(movephys_tests PRIVATE movephys)
movephys_warnings(movephys_tests)
add_test(NAME movephys_tests COMMAND movephys_tests)
