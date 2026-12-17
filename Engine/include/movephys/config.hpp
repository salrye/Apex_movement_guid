// 무브먼트 튜닝 값.
// 단위: 길이 = u(유닛, 대략 1인치), 시간 = 초.
// 손맛을 맞추기 위한 출발점일 뿐, 실제 게임에서 추출한 수치가 아니다.
#pragma once

namespace movephys {

struct MovementConfig {
    double tickRate = 60.0;           // 고정 시뮬레이션 주기(Hz)

    double gravity = 750.0;           // u/s^2

    // 지상 이동
    double walkSpeed = 200.0;
    double sprintSpeed = 300.0;
    double crouchSpeed = 100.0;
    double groundAccel = 10.0;        // 목표 속도에 도달하는 빠르기
    double friction = 5.0;            // 지상 마찰 계수
    double stopSpeed = 100.0;         // 이 속도 이하에서는 이 값 기준으로 마찰 → 딱 멈춤

    // 공중 이동 (에어 스트레이프의 핵심)
    double airAccel = 10.0;
    double airSpeedCap = 30.0;        // 공중에서 한 방향으로 더할 수 있는 최대 속도 성분

    // 점프
    double jumpSpeed = 300.0;         // 최고 높이 = jumpSpeed^2 / (2*gravity) = 60u
    double jumpBufferTime = 0.1;      // 착지 직전에 누른 점프를 기억하는 시간(버니합 판정 완화)

    // 탭 스트레이프: 공중에서 전진 키를 "새로 누를" 때마다(휠 업 한 칸 = 한 번) 속도 방향을 입력 방향(전진 + A/D) 쪽으로 꺾는다.
    //   W 를 누르고 있으면 새로 누른 것이 아니므로 안 된다 → 휠 업 연타 + A/D + 마우스를 같은 쪽으로
    double tapStrafeMaxTurn = 20.0;    // 한 번에 꺾을 수 있는 최대 각도(도)
    double tapStrafeSpeedKeep = 0.99;  // 최대로 꺾을 때 남기는 속도 비율 (덜 꺾으면 덜 잃는다)

    // 벽점프 (월 바운스): 공중에서 벽에 닿은 상태로 점프를 누르면 벽을 차고 튕겨 나간다
    double wallJumpSpeed = 280.0;     // 벽점프 시 위쪽 속도 (현재 상승 속도가 더 크면 그대로 둔다)
    double wallJumpPush = 220.0;      // 벽 바깥 방향으로 더하는 수평 속도
    double wallJumpGraceTime = 0.12;  // 벽에서 막 떨어진 뒤에도 벽점프를 받아주는 시간(초)
    double wallJumpCooldown = 0.25;   // 연속 벽점프 사이 최소 간격(초)
    int maxWallJumps = 3;             // 한 번 공중에 떠 있는 동안 가능한 벽점프 횟수 (착지 시 초기화)
    double wallMaxNormalZ = 0.5;      // 법선 |z| 가 이 값 이하인 면만 벽으로 본다 (약 60도 이상 가파른 면)

    // 집라인: 공중(또는 지상)에서 줄 가까이에서 E(use) → 매달려 탄다
    double ziplineSpeed = 450.0;          // 가로/경사 집라인 목표 속도 (기울기와 상관없이 일정)
    double verticalZiplineSpeed = 550.0;  // 수직 집라인 올라가는 속도
    double ziplineAccel = 1500.0;         // 목표 속도까지 가속/감속 (u/s^2)
    double ziplineGrabRadius = 80.0;     // 손 위치(발 + ziplineHangHeight)에서 줄까지 이 거리 안이면 잡을 수 있다
    double ziplineHangHeight = 76.0;      // 매달렸을 때 줄 ~ 발 높이 차이
    double ziplineJumpSpeed = 250.0;      // 줄에서 점프로 내릴 때 위쪽 속도 (줄 속도는 그대로 가져간다)
    double ziplineJumpPush = 150.0;       // 수직 집라인에서 점프로 내릴 때 시선 방향으로 미는 속도
    double ziplineRegrabCooldown = 0.4;   // 내린 뒤 다시 잡을 수 있기까지(초)
    double verticalZiplineMinZ = 0.9;     // 줄 방향의 |z| 가 이 이상이면 수직 집라인
    double verticalZiplineExitUp = 200.0;   // 수직 집라인 꼭대기에서 내릴 때 위쪽 속도
    double verticalZiplineExitPush = 250.0; // 수직 집라인 꼭대기에서 내릴 때 시선 방향(수평) 속도
    // 줄로 뛰어들기: 줄 방향으로 이 속도보다 빠르게 들어오면 넘는 만큼을 줄 속도에 한 번 더 얹는다
    //   잡을 때 줄 속도 = 들어온 속도 + max(0, 들어온 속도 - ziplineCarryStart)
    double ziplineCarryStart = 200.0;
    double ziplineOverspeedDecay = 40.0; // 목표 속도보다 빠를 때 줄어드는 빠르기 (u/s^2). 가속보다 훨씬 느리다
    // 슈퍼 점프: 줄을 잡은 뒤 이 시간 안에 점프하면 훨씬 높이·멀리 뛴다
    double ziplineSuperJumpWindow = 0.1;  // 초 (60Hz 에서 6틱)
    double ziplineSuperJumpSpeed = 450.0; // 위쪽 속도 (보통 집 점프 250)
    double ziplineSuperJumpPush = 150.0;  // 시선 방향(수평)으로 더하는 속도

    // 슬라이드
    double slideStartSpeed = 250.0;   // 이 속도 이상에서 웅크리면 슬라이드
    double slideEndSpeed = 120.0;     // 이 속도 아래로 떨어지면 슬라이드 종료
    double slideBoost = 120.0;        // 슬라이드 시작 시 한 번 더해주는 속도
    double slideBoostCooldown = 2.0;  // 부스트 재사용 대기시간(초): 슬라이드 연타 방지
    double slideFrictionScale = 0.12; // 슬라이드 중 마찰 배율 (낮을수록 멀리 미끄러짐)

    // 플레이어 충돌 박스
    double hullHalfWidth = 16.0;
    double standHeight = 72.0;
    double crouchHeight = 48.0;

    // 지형
    double stepHeight = 18.0;         // 이 높이 이하의 턱/계단은 걸어서 올라가고, 내려갈 때는 바닥에 붙는다
    double walkableNormalZ = 0.7;     // 바닥 법선의 z 가 이 값 이상이면 서 있을 수 있는 면 (약 45.6도 이하 경사)
    double groundLeaveSpeed = 180.0;  // 위로 이보다 빠르면 바닥에 붙이지 않는다 (경사로 끝에서 튀어 오르기)

    double dt() const { return 1.0 / tickRate; }
};

}  // namespace movephys
