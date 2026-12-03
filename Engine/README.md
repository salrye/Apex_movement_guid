# MovePhys — 무브먼트 물리 엔진 (C++20)

Quake/Source 계열 무브먼트 모델을 기반으로 한 1인칭 이동 물리 엔진.
지상 이동, 마찰, 점프, 에어 스트레이프, 버니합, 슬라이드, 슬라이드 점프, AABB 충돌을 구현한다.

## 빌드 / 실행

필요: g++ 14 (MinGW), CMake 3.20+, Ninja — 이 PC에 이미 설치되어 있음.

```sh
cmake --preset debug          # 구성
cmake --build --preset debug  # 빌드
ctest --preset debug          # 테스트
./build/debug/movephys_demo   # 데모 (속도 변화 표 출력)
./build/debug/movephys_game   # 그래픽 샌드박스 (raylib, 첫 구성 때 git 으로 자동 다운로드)
```

VS Code: 실행 및 디버그(Ctrl+Shift+D) → `Debug: game (graphics)` → F5.

### 그래픽 샌드박스 조작

| 키 | 기능 |
|---|---|
| W, 마우스 휠 업 | 전진. 휠은 한 칸 = W 한 틱 (탭 스트레이프용) |
| S | 후진 |
| A | 왼쪽 이동 |
| D | 오른쪽 이동 |
| 마우스 이동 | 시선 |
| Shift | 달리기. 누르고 있을 필요 없이 한 번 누르면 켜지고, 다시 누르면 꺼짐 (토글). 점프·웅크리기(슬라이드)·전진 중단 시 자동으로 꺼짐 |
| Space, 마우스 휠 다운 | 점프 (휠 연타 = 버니합). 공중에서 벽에 닿아 있을 때 누르면 벽점프 |
| Ctrl | 웅크리기, 빠를 때 슬라이드, 공중에서 다리 끌어올리기 |
| 1~6 | 구역 이동: 직선 주로 / 계단 / 턱 40·56·70·90 / 슬라이드 터널 / 얇은 벽 / 기둥 숲 |
| R | 현재 구역 처음으로 |
| P, N | 일시정지, 한 틱씩 진행 |
| T | 슬로모션 x0.25 |
| V | 1인칭 / 3인칭 (충돌 박스와 속도 벡터 표시) |
| Esc | 메뉴 열기/닫기: 계속하기, 물리 틱 속도(60/120/144/200/240Hz), 마우스 감도, 종료. 메뉴 중에는 물리 정지 |

**마우스 감도**: Esc 메뉴에서 조절한다. Apex 와 같은 공식(마우스 1카운트당 0.022도 x 감도)이라 같은 DPI 면 Apex 감도 숫자를 그대로 넣으면 된다. 기본값 5.0, 범위 0.1~20.
좌/우 화살표(또는 A/D) = 0.1씩, Shift 를 누른 채면 1.0씩. 마우스로는 −/+ 클릭 또는 숫자 위에서 휠.
감도와 틱 속도는 실행 파일 옆 `movephys_settings.ini` 에 저장되어 다음 실행 때 그대로 적용된다.
| F1 | 도움말 숨기기 |
| F2 | 무빙 커맨드 창: 기술 8개의 입력 순서와 성공 횟수 (↑/↓ 로 선택). 성공하면 SUCCESS! 표시 |
| F3 | 입력 키 표시 켜기/끄기 (W·A·S·D, 휠 업/다운, Shift 토글 상태, Ctrl, Space, 마우스 좌우 회전) |

화면 왼쪽에는 방금 성공한 기술이 자동으로 뜬다 (SLIDE, SLIDE JUMP, JUMP SLIDE, AIR STRAFE, BHOP xN, WALL BOUNCE).
판정 규칙은 `game/moves.cpp`, 테스트는 `tests/tests.cpp` 의 "판정:" 항목.

VS Code: CMake Tools 확장이 `CMakePresets.json` 을 자동으로 읽는다.
하단 상태바에서 preset `debug` 선택 → Build / Run.

## 구조

| 파일 | 역할 |
|---|---|
| `include/movephys/vec3.hpp` | 3D 벡터, yaw → 앞/오른쪽 방향 |
| `include/movephys/config.hpp` | 튜닝 값 (속도, 중력, 마찰, 슬라이드…) |
| `include/movephys/collision.hpp`, `src/collision.cpp` | AABB 충돌, 축 분리 이동, 바닥 찾기 |
| `include/movephys/movement.hpp`, `src/movement.cpp` | 한 틱의 이동 물리 (핵심) |
| `include/movephys/simulation.hpp` | 고정 타임스텝 루프 + 렌더 보간 |
| `demo/main.cpp` | 입력 시나리오 재생 데모 |
| `tests/tests.cpp` | 동작 검증 테스트 |

## 한 틱의 순서

1. 입력 → 원하는 방향(wishDir)과 속도(wishSpeed)
2. 웅크리기(머리 위 공간 검사) / 슬라이드 시작·종료
3. 점프 (착지한 그 틱에 점프 = 마찰 0 → 버니합)
4. 지상: 마찰 → 가속 / 공중: 공중 가속(airSpeedCap 제한 → 에어 스트레이프)
5. 중력
6. x → y → z 축 분리 이동 + 충돌
7. 바닥 판정 + 바닥 높이에 맞추기

## 구현된 지형 처리

- 계단 오르기/내려가기: `stepHeight`(18u) 이하의 턱은 걸어서 오르고, 내려갈 때 바닥에 붙는다
- 고속 이동 분할: 한 번에 8u 이하로 쪼개 움직여 얇은 벽을 뚫지 않는다
- 공중 웅크리기: 다리를 끌어올려 머리 높이는 유지 → 더 높은 턱(최대 약 84u)을 넘는다

## 다음 단계

- 경사로: 지금 월드는 상자(AABB)뿐이라 경사면이 없다. 경사면을 넣으려면 충돌 방식을
  "평면/삼각형 + 법선 기준 속도 깎기(clip velocity)"로 확장해야 한다
- 맨틀(벽 넘기), 월바운스, 집라인
- 튜닝 값을 실측값에 맞추기 (Research 폴더 자료조사)
