# 엔진 설계

## 구성

```
movephys (라이브러리, Engine/include + Engine/src)
├─ vec3        3D 벡터, yaw → 앞/오른쪽 방향
├─ config      튜닝 값 (MovementConfig)
├─ collision   충돌 인터페이스(CollisionWorld::trace), 상자 월드 구현(BoxWorld)
├─ movement    Player 상태, 한 틱 갱신(tickPlayer)
└─ simulation  고정 타임스텝 루프, 렌더 보간
        ▲
        ├─ Engine/game   raylib 1인칭 샌드박스 (입력·렌더링만, 물리는 엔진에 위임)
        ├─ Engine/demo   콘솔 데모 (정해진 입력 재생)
        └─ Engine/tests  동작 검증 테스트
```

엔진은 그래픽/입력 라이브러리에 의존하지 않는다. 다른 렌더러(Unreal, Godot 등)에도 그대로 붙일 수 있다.

## 좌표계와 단위

- 엔진: x/y 수평, **z 위쪽**, 길이 u(약 1인치), 시간 초
- 플레이어 위치 = **발 중앙**. 충돌 박스 폭 32u, 키 72u(웅크리면 48u)
- raylib(y 위쪽, 미터)로 바꿀 때: `(x, y, z)_raylib = (x, z, -y)_engine * 0.0254`

## 고정 타임스텝

물리는 항상 1/60초 간격으로 계산한다. 화면이 30fps 든 240fps 든 같은 입력이면 같은 결과가 나온다.
렌더링은 직전 틱과 현재 틱 위치를 보간(alpha)해서 부드럽게 그린다.

## 한 틱의 순서 (`tickPlayer`)

1. 입력 → 원하는 방향(wishDir)과 속도(wishSpeed)
2. 점프 입력: 누른 순간만 인정하고 0.1초 버퍼에 저장.
   달리기 토글: 누를 때마다 켜기/끄기, 전진 입력이 없으면 꺼짐 (점프·웅크리기에서도 꺼짐)
3. 웅크리기: 일어서기 전 머리 위 공간 검사. 공중에서는 다리를 끌어올리는 방식
4. 슬라이드: 지상 + 웅크림 + 일정 속도 이상이면 시작, 쿨다운이 끝났으면 부스트
5. 점프: 지상에서 버퍼에 점프가 있으면 수직 속도 부여 (착지 틱 점프 → 마찰 0 → 버니합).
   공중이면서 최근 벽에 닿았으면 벽점프: 벽 쪽 속도 제거 + 벽 바깥·위쪽 속도 (월 바운스)
6. 지상: 마찰 → 가속 / 공중: 공중 가속(airSpeedCap 제한 → 에어 스트레이프)
7. 중력
8. 이동: trace 로 경로 전체를 검사하며 미끄러지듯 이동(slideMove: 막힌 면을 따라 속도를 깎음).
   지상에서는 "계단 높이만큼 올라가서 이동 → 내려오기"도 시도해 더 멀리 간 쪽 선택(stepSlideMove)
9. 바닥 판정: 발 아래를 trace 해서 법선 z ≥ 0.7(약 45.6도 이하)인 면이면 착지·붙이기.
   방금까지 지상이었으면 계단 높이만큼 아래까지 찾는다

## 핵심 공식

```
가속:      add = wishSpeed − dot(vel, wishDir);  add > 0 이면 vel += wishDir · min(accel·wishSpeed·dt, add)
공중 가속: add = min(wishSpeed, airSpeedCap) − dot(vel, wishDir)  (나머지 동일)
마찰:      speed −= max(speed, stopSpeed) · friction · dt
```

진행 방향과 수직으로 입력하면 dot ≈ 0 이라 공중에서도 매 틱 airSpeedCap 만큼 더해진다.
시선을 돌리며 반복하면 속도가 계속 늘어나는 것이 에어 스트레이프다.

## 한계

- 엔진은 경사면을 처리할 수 있지만, 자체 상자 월드(BoxWorld)로는 경사면을 만들 수 없다.
  경사 지형은 Unreal 등 다른 CollisionWorld 구현에서 쓰인다 (테스트에서는 SlopeWorld 로 검증)
- 맨틀, 탭 스트레이프, 슈퍼글라이드 미구현 (`Research/README.md` 현황표 참고)

## 충돌 인터페이스

엔진은 월드에 한 가지만 묻는다: `trace(start, end, hull)` — 박스를 밀었을 때 어디서 막히고 막힌 면의 법선은 무엇인가.

| 구현 | 용도 |
|---|---|
| `BoxWorld` | 축 정렬 상자 목록. 테스트, raylib 샌드박스 |
| (예정) Unreal 어댑터 | `UWorld::SweepSingleByChannel` + `FCollisionShape::MakeBox` 로 trace 구현. 단위 u → cm 는 x2.54 |

표면에서 `kCollisionSkin`(0.01u) 만큼 띄워 멈추므로, 위치는 면에서 아주 조금 떨어져 있다.
