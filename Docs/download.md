# 다운로드 · 코드

[← 처음으로](../README.md) · [← 무빙 설명](moves.md)

## 실행 파일 다운로드

**[⬇️ MovePhysUE_Windows.zip 받기 (v0.1.0)](https://github.com/salrye/Apex_movement_guid/releases/latest)** — Windows 64비트, 약 270MB

받은 뒤에는 Unreal Engine 을 설치할 필요가 없다. zip 을 풀고 폴더 안의 `MovePhysUE.exe` 를 실행하면 된다.
처음 실행할 때 Visual C++ 런타임 / DirectX 설치 창이 뜨면 그대로 설치한다.

## 소스 코드로 실행

```sh
git clone https://github.com/salrye/Apex_movement_guid.git
```

이 저장소에는 두 가지 버전이 있다. 둘 다 같은 무브먼트 엔진(`Engine/src`)과 같은 맵·판정 코드를 쓴다.

| 버전 | 특징 | 필요한 것 |
|---|---|---|
| **Unreal** (`Unreal/MovePhysUE`) | 1인칭 화면, 메인 화면, 무빙 트레이너(커맨드 보기), 난이도별 코스, Esc 설정 메뉴 | Unreal Engine 5.8, Visual Studio 2022 ("C++를 사용한 게임 개발") |
| **raylib 샌드박스** (`Engine/`) | 가볍고 빌드가 빠름, 3인칭 디버그 화면, 단위 테스트 | g++ 14 (MinGW), CMake 3.20+, Ninja |

### Unreal 버전

1. `Unreal/MovePhysUE/MovePhysUE.uproject` 를 더블클릭한다 (모듈을 다시 빌드할지 물으면 **Yes**)
2. 에디터가 열리면 **Play** (Alt+P) → 뷰포트를 클릭해 마우스를 잡는다
3. Esc 로 플레이를 멈춘다

> `Unreal/` 은 저장소의 `Engine/` 코드를 상대 경로로 가져다 컴파일한다. `MovePhysUE` 폴더만 다른 곳으로 옮기면 빌드되지 않는다.

**직접 exe 만들기**: 에디터에서 **Platforms → Windows → Package Project** 를 고르고 출력 폴더를 지정한다. 패키징에 필요한 설정(엔진 빈 맵, 격자 재질, 한글 글꼴 포함)은 `Config/DefaultGame.ini` 에 들어 있다.

### raylib 샌드박스

```sh
cd Engine
cmake --preset debug
cmake --build --preset debug
ctest --preset debug              # 테스트
./build/debug/movephys_game       # 그래픽 샌드박스 (raylib 은 첫 구성 때 자동 다운로드)
```

VS Code: 실행 및 디버그(Ctrl+Shift+D) → `Debug: game (graphics)` → F5

자세한 조작키는 [`Engine/README.md`](../Engine/README.md) 에 있다.

## 기본 조작

| 키 | 기능 |
|---|---|
| W / 휠 업 | 전진 (휠 한 칸 = 탭 스트레이프 한 번) |
| A · S · D | 왼쪽 · 뒤 · 오른쪽 |
| 마우스 | 시선 |
| Shift | 달리기 토글 |
| Space / 휠 다운 | 점프 (휠 연타 = 버니합, 공중에서 벽에 닿았을 때 = 벽점프) |
| Ctrl | 웅크리기 / 슬라이드 |
| E | 집라인 잡기 |
| R | 현재 구역 처음으로 |
| V | 1인칭 / 3인칭 |
| T | 슬로모션 x0.25 |

## 폴더 구조

| 폴더 | 내용 |
|---|---|
| [`Research/`](../Research/README.md) | 자료조사: 기술별 입력 방법, 엔진 배경, 측정값 |
| [`Docs/`](architecture.md) | 설계 문서: 틱 순서, 좌표계, 충돌 방식 |
| [`Engine/`](../Engine/README.md) | C++20 무브먼트 엔진, raylib 샌드박스, 테스트 |
| `Unreal/` | Unreal Engine 5.8 프로젝트와 MovePhys 플러그인 |
| `.vscode/` | VS Code 빌드·디버그 설정 |

흐름: `Research/measurements` 의 측정값 → `Engine/include/movephys/config.hpp` 튜닝 값 → 샌드박스에서 확인

## 브랜치

- `main`: 안정 버전
- `dev`: 작업 브랜치. 단위 작업이 끝나면 `main` 에 합친다
