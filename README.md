# Apex_movement_guid

Apex Legends 스타일 무브먼트(슬라이드, 버니합, 에어 스트레이프 등)를 조사하고,
그 동작을 독립적으로 재현한 C++ 물리 엔진과 연습용 샌드박스를 만드는 프로젝트.

> Apex 의 엔진 코드를 복사하는 것이 아니라, 관찰 가능한 동작을 참고한 근사 구현이다.
> 게임 에셋(캐릭터, 맵, 로고)은 사용하지 않는다.

## 폴더

| 폴더 | 내용 |
|---|---|
| [`Research/`](Research/README.md) | 자료조사: 기술별 입력 방법, 엔진 배경, 측정값 |
| [`Docs/`](Docs/architecture.md) | 설계 문서: 틱 순서, 좌표계, 충돌 방식 |
| [`Engine/`](Engine/README.md) | C++20 무브먼트 엔진, 그래픽 샌드박스(raylib), 테스트 |
| `.vscode/` | VS Code 빌드·디버그 설정 |

흐름: `Research/measurements` 의 측정값 → `Engine/include/movephys/config.hpp` 튜닝 값 → 샌드박스에서 확인

## 빠른 시작

필요: g++ 14 (MinGW), CMake 3.20+, Ninja, git

```sh
cd Engine
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
./build/debug/movephys_game     # 그래픽 샌드박스
```

VS Code: 실행 및 디버그(Ctrl+Shift+D) → `Debug: game (graphics)` → F5

## 브랜치

- `main`: 안정 버전
- `dev`: 작업 브랜치. 단위 작업이 끝나면 `main` 에 합친다
