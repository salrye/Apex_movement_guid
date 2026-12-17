#include "MovePhysCharacter.h"

#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "MovePhysMovementComponent.h"
#include "MovePhysTestMap.h"
#include "map.hpp"
#include "MovePhysUnits.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	constexpr double TickRates[] = {60.0, 120.0, 144.0, 200.0, 240.0};
	constexpr int32 TickRateCount = UE_ARRAY_COUNT(TickRates);
	// 설정 저장 위치: Saved/Config/Windows/GameUserSettings.ini 의 이 섹션
	const TCHAR* SettingsSection = TEXT("MovePhys");
	// 메뉴에서 좌/우를 누르고 있을 때: 0.35초 뒤부터 0.05초마다 반복
	constexpr float RepeatDelay = 0.35f;
	constexpr float RepeatInterval = 0.05f;
	constexpr double MaxPitch = 89.0;
	// 3인칭 카메라: 눈 위치에서 뒤로 160u, 위로 30u
	constexpr double ThirdPersonBackU = 160.0;
	constexpr double ThirdPersonUpU = 30.0;
}

AMovePhysCharacter::AMovePhysCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	// 루트 = 발 위치. 회전하지 않는다 (충돌 박스는 항상 축 정렬)
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetFieldOfView(100.0f);
	Camera->bUsePawnControlRotation = false;

	Movement = CreateDefaultSubobject<UMovePhysMovementComponent>(TEXT("MovePhys"));
}

void AMovePhysCharacter::BeginPlay()
{
	Super::BeginPlay();
	// 입력보다 이동 컴포넌트가 늦게 틱하도록: 캐릭터(입력) → 컴포넌트(물리)
	Movement->AddTickPrerequisiteActor(this);
	// 물리 한 틱마다 무빙 판정 (슬라이드 점프, 버니합 ...)
	Movement->OnPhysicsTick = [this](const movephys::Player& P, const movephys::Input& In, double SimTime)
	{
		Tracker.onTick(P, In, SimTime, Movement->GetConfig());
	};
	Movement->SetZiplines(AMovePhysTestMap::Shared().ziplines);
	LoadSettings();  // 물리 틱 속도도 여기서 정해진다 → 트레이너 커맨드는 그 뒤에 만든다
	RebuildTrainerCombos();
	RespawnAt(0);
	// 시작 화면 = 메인 화면 (명령줄 -MovePhysQuick=N 이면 숫자 키 N 위치의 맵에서 바로 시작: 화면 확인용)
	int32 StartQuick = 0;
	const std::vector<int>& StartSpawns = AMovePhysTestMap::Shared().quickSpawns;
	if (FParse::Value(FCommandLine::Get(), TEXT("MovePhysQuick="), StartQuick) && StartQuick >= 1 &&
	    StartQuick <= static_cast<int32>(StartSpawns.size()))
	{
		EnterMapTest();
		RespawnAt(StartSpawns[static_cast<size_t>(StartQuick - 1)]);
	}
	else
	{
		EnterMainScreen();  // 시작 화면 = 메인 화면 (무빙 트레이너 / 자유 연습)
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void AMovePhysCharacter::RespawnAt(int32 Index)
{
	const TArray<FMovePhysSpawnPoint> Spawns = AMovePhysTestMap::GetSpawnPoints();
	if (!Spawns.IsValidIndex(Index))
	{
		return;
	}
	SpawnIndex = Index;
	ViewYaw = Spawns[Index].YawDeg;
	ViewPitch = 0.0;
	Movement->Respawn(Spawns[Index].Feet);
	Tracker.reset();
	InputLog.clear();
	LaneEndNextSpawn = -1;
}

void AMovePhysCharacter::LogPressedKeys(APlayerController* PC)
{
	struct FLogged
	{
		FKey Key;
		const char* Name;
	};
	static const FLogged Keys[] = {
		{EKeys::W, "W"}, {EKeys::A, "A"}, {EKeys::S, "S"}, {EKeys::D, "D"},
		{EKeys::LeftShift, "Shift"}, {EKeys::LeftControl, "Ctrl"}, {EKeys::SpaceBar, "Space"}, {EKeys::E, "E"},
		{EKeys::MouseScrollUp, "Wheel up"}, {EKeys::MouseScrollDown, "Wheel dn"},
	};
	for (const FLogged& K : Keys)
	{
		if (PC->WasInputKeyJustPressed(K.Key))
		{
			InputLog.push(K.Name, RealTime);
		}
	}
}

void AMovePhysCharacter::PollKeyEvents(APlayerController* PC, std::vector<game::KeyEvent>& Out) const
{
	struct FMapped
	{
		FKey Key;
		game::Key Game;
	};
	// W 가 Shift 보다 앞: 같은 프레임에 눌렀을 때 "W 다음 Shift" 순서로 들어가게 (커맨드 순서 검사)
	static const FMapped Keys[] = {
		{EKeys::W, game::Key::W}, {EKeys::A, game::Key::A}, {EKeys::S, game::Key::S}, {EKeys::D, game::Key::D},
		{EKeys::LeftShift, game::Key::Shift}, {EKeys::RightShift, game::Key::Shift},
		{EKeys::LeftControl, game::Key::Ctrl}, {EKeys::RightControl, game::Key::Ctrl}, {EKeys::SpaceBar, game::Key::Space},
		{EKeys::E, game::Key::E}, {EKeys::MouseScrollUp, game::Key::WheelUp}, {EKeys::MouseScrollDown, game::Key::WheelDown},
	};
	for (const FMapped& K : Keys)
	{
		if (PC->WasInputKeyJustPressed(K.Key))
		{
			Out.push_back({K.Game, true, RealTime});
		}
		const bool bWheel = K.Game == game::Key::WheelUp || K.Game == game::Key::WheelDown;
		if (!bWheel && PC->WasInputKeyJustReleased(K.Key))
		{
			Out.push_back({K.Game, false, RealTime});
		}
	}
}

void AMovePhysCharacter::UpdateMouseDirection(APlayerController* PC, std::vector<game::KeyEvent>& Out)
{
	double Dx = 0.0;
	double Dy = 0.0;
	PC->GetInputMouseDelta(Dx, Dy);
	const int32 Dir = Dx >= 1.0 ? 1 : (Dx <= -1.0 ? -1 : 0);
	auto KeyOf = [](int32 D) { return D < 0 ? game::Key::MouseLeft : game::Key::MouseRight; };
	if (Dir != 0)
	{
		MouseLastMoveTime = RealTime;
		if (Dir != MouseDir)
		{
			if (MouseDir != 0)
			{
				Out.push_back({KeyOf(MouseDir), false, RealTime});
			}
			Out.push_back({KeyOf(Dir), true, RealTime});
			MouseDir = Dir;
		}
	}
	else if (MouseDir != 0 && RealTime - MouseLastMoveTime > MouseStopDelay)
	{
		Out.push_back({KeyOf(MouseDir), false, RealTime});
		MouseDir = 0;
	}
}

// ---------------------------------------------------------------------------
// 트레이너 ↔ 맵 테스트
// ---------------------------------------------------------------------------

void AMovePhysCharacter::RebuildTrainerCombos()
{
	// 타이밍 창은 지금 엔진 설정(물리 틱 속도 포함)으로 평지에서 직접 재서 만든다
	const movephys::MovementConfig Cfg = Movement->GetConfig();
	const game::ComboTimings Timings = game::measureTimings(
		Cfg, [Cfg](movephys::Player& P, const movephys::Input& In) { UMovePhysMovementComponent::TickFlatGround(P, In, Cfg); });
	Trainer.setCombos(game::buildCombos(Cfg, Timings));
}

void AMovePhysCharacter::EnterTrainer()
{
	SetMenuOpen(false);
	Trainer.showMenu();
	bMainScreen = false;
	bTrainerMode = true;
	Movement->bPaused = true;  // 트레이너 화면에서는 캐릭터가 움직이지 않는다
}

// ---------------------------------------------------------------------------
// 메인 화면: 무빙 트레이너 / 자유 연습(통합맵) / 설정 / 종료
// ---------------------------------------------------------------------------

void AMovePhysCharacter::EnterMainScreen()
{
	SetMenuOpen(false);
	bMainScreen = true;
	bTrainerMode = true;  // 맵은 그리지 않고 글자만 (트레이너 화면과 같이)
	Movement->bPaused = true;
	MainSelection = MainTrainer;
}

void AMovePhysCharacter::EnterFreePlay()
{
	// 자유 연습: 연습 여부와 상관없이 통합맵의 1번 레인에서 시작. 숫자 키 1-9 로 어디든 간다
	bMainScreen = false;
	bTrainerMode = false;
	Movement->bPaused = false;
	KeyEvents.clear();
	const std::vector<int>& Quick = AMovePhysTestMap::Shared().quickSpawns;
	RespawnAt(Quick.empty() ? 0 : Quick[0]);
}

void AMovePhysCharacter::QuitGame(APlayerController* PC)
{
	SaveSettings();
	PC->ConsoleCommand(TEXT("quit"));
}

void AMovePhysCharacter::HandleMainKeys(APlayerController* PC)
{
	Movement->SetFrameInput(0.0f, 0.0f, false, false, ViewYaw);
	if (PC->WasInputKeyJustPressed(EKeys::Up) || PC->WasInputKeyJustPressed(EKeys::W))
	{
		MainSelection = (MainSelection + MainItemCount - 1) % MainItemCount;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Down) || PC->WasInputKeyJustPressed(EKeys::S))
	{
		MainSelection = (MainSelection + 1) % MainItemCount;
	}
	if (!PC->WasInputKeyJustPressed(EKeys::Enter) && !PC->WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		return;
	}
	switch (MainSelection)
	{
		case MainTrainer: EnterTrainer(); break;
		case MainFreePlay: EnterFreePlay(); break;
		case MainSettings: SetMenuOpen(true); break;
		case MainQuit: QuitGame(PC); break;
		default: break;
	}
}

const game::Combo* AMovePhysCharacter::GetCurrentCombo() const
{
	const game::TestMap& Map = AMovePhysTestMap::Shared();
	const std::vector<game::Combo>& Combos = Trainer.combos();
	const movephys::Player* P = Movement->GetPlayer();
	if (!P) return nullptr;
	const movephys::Vec3 Pos = P->pos;
	if (const game::CourseSection* S = Map.sectionAt(Pos))
	{
		for (const game::Combo& C : Combos)
		{
			if (S->combo == C.name) return &C;
		}
	}
	const int32 Guide = Map.guideAt(Pos);
	if (Guide >= 0)
	{
		const game::Move Target = Map.guides[static_cast<size_t>(Guide)].target;
		for (const game::Combo& C : Combos)
		{
			if (C.move == Target && C.course == nullptr) return &C;
		}
	}
	return nullptr;
}

void AMovePhysCharacter::EnterMapTest()
{
	bMainScreen = false;
	bTrainerMode = false;
	Movement->bPaused = false;
	KeyEvents.clear();

	// 방금 연습한 커맨드(없으면 연습한 첫 커맨드)의 코스 또는 가이드맵에서 시작
	const game::TestMap& Map = AMovePhysTestMap::Shared();
	const std::vector<game::Combo>& Combos = Trainer.combos();
	size_t Pick = Trainer.currentIndex();
	if (Pick >= Combos.size() || !Trainer.progress(Pick).practiced)
	{
		for (size_t i = 0; i < Combos.size(); ++i)
		{
			if (Trainer.progress(i).practiced)
			{
				Pick = i;
				break;
			}
		}
	}
	int32 Spawn = 0;
	if (Pick < Combos.size())
	{
		const game::Combo& C = Combos[Pick];
		for (size_t i = 0; i < Map.spawns.size(); ++i)
		{
			const bool bCourse = C.course != nullptr && Map.spawns[i].name == C.course;
			const bool bGuide = C.course == nullptr && Map.spawns[i].guide >= 0 &&
			                    Map.guides[static_cast<size_t>(Map.spawns[i].guide)].target == C.move;
			if (bCourse || bGuide)
			{
				Spawn = static_cast<int32>(i);
				break;
			}
		}
	}
	RespawnAt(Spawn);
}

void AMovePhysCharacter::HandleTrainerKeys(APlayerController* PC)
{
	Movement->SetFrameInput(0.0f, 0.0f, false, false, ViewYaw);

	auto Nav = [&](const FKey& Key, game::Trainer::Nav N)
	{
		if (PC->WasInputKeyJustPressed(Key))
		{
			Trainer.onNav(N, RealTime);
		}
	};
	const bool bMenu = Trainer.screen() == game::Trainer::Screen::Menu;
	Nav(EKeys::Up, game::Trainer::Nav::Up);
	Nav(EKeys::Down, game::Trainer::Nav::Down);
	if (bMenu)
	{
		Nav(EKeys::W, game::Trainer::Nav::Up);
		Nav(EKeys::S, game::Trainer::Nav::Down);
	}
	Nav(EKeys::Enter, game::Trainer::Nav::Enter);
	if (bMenu && PC->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		EnterMainScreen();  // 트레이너 목록에서 Backspace = 메인 화면
		return;
	}
	Nav(EKeys::BackSpace, game::Trainer::Nav::Back);

	// 목록 화면에서도 넘긴다: 트레이너가 "지금 누르고 있는 키"를 알아야 미리 누른 W 등을 인식한다
	for (const game::KeyEvent& E : FrameEvents)
	{
		Trainer.onKey(E);
	}
	Trainer.update(RealTime);
	if (Trainer.takeMapTestRequest())
	{
		EnterMapTest();
	}
}

FString AMovePhysCharacter::GetAreaName() const
{
	const TArray<FMovePhysSpawnPoint> Spawns = AMovePhysTestMap::GetSpawnPoints();
	return Spawns.IsValidIndex(SpawnIndex) ? Spawns[SpawnIndex].Name : FString();
}

// ---------------------------------------------------------------------------
// 설정 (감도, 물리 틱 속도)
// ---------------------------------------------------------------------------

void AMovePhysCharacter::LoadSettings()
{
	if (!GConfig)
	{
		return;
	}
	float Saved = Sensitivity;
	if (GConfig->GetFloat(SettingsSection, TEXT("Sensitivity"), Saved, GGameUserSettingsIni))
	{
		Sensitivity = FMath::Clamp(Saved, MinSensitivity, MaxSensitivity);
	}
	int32 SavedRate = TickRateIndex;
	if (GConfig->GetInt(SettingsSection, TEXT("TickRateIndex"), SavedRate, GGameUserSettingsIni))
	{
		TickRateIndex = FMath::Clamp(SavedRate, 0, TickRateCount - 1);
	}
	GConfig->GetBool(SettingsSection, TEXT("ThirdPerson"), bThirdPerson, GGameUserSettingsIni);
	Movement->SetTickRate(TickRates[TickRateIndex]);
}

void AMovePhysCharacter::SaveSettings() const
{
	if (!GConfig)
	{
		return;
	}
	GConfig->SetFloat(SettingsSection, TEXT("Sensitivity"), Sensitivity, GGameUserSettingsIni);
	GConfig->SetInt(SettingsSection, TEXT("TickRateIndex"), TickRateIndex, GGameUserSettingsIni);
	GConfig->SetBool(SettingsSection, TEXT("ThirdPerson"), bThirdPerson, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void AMovePhysCharacter::ChangeSensitivity(float Delta)
{
	const float Next = FMath::Clamp(FMath::RoundToFloat((Sensitivity + Delta) * 100.0f) / 100.0f, MinSensitivity, MaxSensitivity);
	if (Next != Sensitivity)
	{
		Sensitivity = Next;
		SaveSettings();
	}
}

void AMovePhysCharacter::ChangeTickRate(int32 Delta)
{
	const int32 Next = FMath::Clamp(TickRateIndex + Delta, 0, TickRateCount - 1);
	if (Next != TickRateIndex)
	{
		TickRateIndex = Next;
		Movement->SetTickRate(TickRates[TickRateIndex]);
		RebuildTrainerCombos();
		SaveSettings();
	}
}

// ---------------------------------------------------------------------------
// F8 메뉴: 열려 있는 동안 물리는 멈추고, 키는 메뉴 조작에만 쓴다
// ---------------------------------------------------------------------------

void AMovePhysCharacter::SetMenuOpen(bool bOpen)
{
	if (bOpen == bMenuOpen)
	{
		return;
	}
	bMenuOpen = bOpen;
	if (bOpen)
	{
		bPausedBeforeMenu = Movement->bPaused;
		Movement->bPaused = true;
		MenuSelection = MenuSensitivity;
	}
	else
	{
		Movement->bPaused = bPausedBeforeMenu;
	}
	MenuRepeatTimer = 0.0f;
}

void AMovePhysCharacter::HandleMenuKeys(APlayerController* PC, float DeltaSeconds)
{
	auto Pressed = [PC](FKey A, FKey B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
	auto Down = [PC](FKey A, FKey B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B); };

	if (Pressed(EKeys::Up, EKeys::W))
	{
		MenuSelection = (MenuSelection + MenuItemCount - 1) % MenuItemCount;
	}
	if (Pressed(EKeys::Down, EKeys::S))
	{
		MenuSelection = (MenuSelection + 1) % MenuItemCount;
	}
	const bool bEnter = PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar);
	if (bEnter)
	{
		switch (MenuSelection)
		{
			case MenuResume: SetMenuOpen(false); return;
			case MenuMainScreen: EnterMainScreen(); return;
			case MenuQuit: QuitGame(PC); return;
			default: break;
		}
	}

	// 좌/우: 누른 순간 한 번, 계속 누르고 있으면 반복
	int32 Dir = 0;
	const bool bLeft = Down(EKeys::Left, EKeys::A);
	const bool bRight = Down(EKeys::Right, EKeys::D);
	if (Pressed(EKeys::Left, EKeys::A) || Pressed(EKeys::Right, EKeys::D))
	{
		Dir = bRight ? 1 : -1;
		MenuRepeatTimer = RepeatDelay;
	}
	else if (bLeft != bRight)
	{
		MenuRepeatTimer -= DeltaSeconds;
		if (MenuRepeatTimer <= 0.0f)
		{
			Dir = bRight ? 1 : -1;
			MenuRepeatTimer = RepeatInterval;
		}
	}
	// 마우스 휠도 값 조절에 쓴다
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) Dir = 1;
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) Dir = -1;
	// 켜기/끄기 칸: 좌/우 또는 Enter 로 바꾼다
	const bool bToggle = (Dir != 0 && (Pressed(EKeys::Left, EKeys::A) || Pressed(EKeys::Right, EKeys::D) ||
	                                   PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ||
	                                   PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))) ||
	                     bEnter;
	if (bToggle)
	{
		switch (MenuSelection)
		{
			case MenuThirdPerson: bThirdPerson = !bThirdPerson; SaveSettings(); return;
			case MenuSlowMo: Movement->TimeScale = Movement->TimeScale == 1.0f ? 0.25f : 1.0f; return;
			case MenuPause: bPausedBeforeMenu = !bPausedBeforeMenu; return;
			case MenuHelp: bHelpOpen = !bHelpOpen; return;
			default: break;
		}
	}
	if (Dir == 0)
	{
		return;
	}

	if (MenuSelection == MenuSensitivity)
	{
		const bool bCoarse = Down(EKeys::LeftShift, EKeys::RightShift);  // Shift = 1.0씩
		ChangeSensitivity(Dir * (bCoarse ? 1.0f : 0.1f));
	}
	else if (MenuSelection == MenuTickRate)
	{
		ChangeTickRate(Dir);
	}
}

// ---------------------------------------------------------------------------
// 게임 입력
// ---------------------------------------------------------------------------

void AMovePhysCharacter::HandleKeys(APlayerController* PC, float DeltaSeconds)
{
	// 시선: 1카운트 = 0.022도 x 감도 (DefaultInput.ini 에서 마우스 축 배율·스무딩·FOV 보정을 꺼 두었으므로 델타 = 카운트)
	double Dx = 0.0;
	double Dy = 0.0;
	PC->GetInputMouseDelta(Dx, Dy);
	MouseTurn += (Dx - MouseTurn) * FMath::Min(1.0, 12.0 * DeltaSeconds);
	LogPressedKeys(PC);
	// 커맨드가 바뀌면(다른 레인/구간으로 이동) 입력 기록을 새로 시작한다
	const game::Combo* Current = GetCurrentCombo();
	if (Current != LastCombo)
	{
		KeyEvents.clear();
		LastCombo = Current;
	}
	// 마우스 방향은 시선을 돌릴 때마다 생기므로, 지금 커맨드에 마우스가 있을 때만 기록한다
	bool bLogMouse = false;
	if (Current)
	{
		for (const game::ComboStep& S : Current->steps)
		{
			for (const game::Token& Tk : S.tokens)
			{
				bLogMouse = bLogMouse || game::isMouse(Tk.key);
			}
		}
	}
	for (const game::KeyEvent& E : FrameEvents)
	{
		if (bLogMouse || !game::isMouse(E.key))
		{
			KeyEvents.push_back(E);
		}
	}
	if (KeyEvents.size() > MaxKeyEvents)
	{
		KeyEvents.erase(KeyEvents.begin(), KeyEvents.begin() + static_cast<std::ptrdiff_t>(KeyEvents.size() - MaxKeyEvents));
	}
	// 트레이너로 돌아가기
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace))
	{
		EnterTrainer();
		return;
	}
	const double DegPerInput = DegPerCount * Sensitivity;
	ViewYaw = FMath::UnwindDegrees(ViewYaw + Dx * DegPerInput);
	ViewPitch = FMath::Clamp(ViewPitch + Dy * DegPerInput, -MaxPitch, MaxPitch);

	// 누른 순간 입력
	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar) || PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		Movement->PressJump();
	}
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		Movement->PulseForward();  // 휠 업 = 전진 한 틱 (탭 스트레이프용)
	}
	if (PC->WasInputKeyJustPressed(EKeys::LeftShift) || PC->WasInputKeyJustPressed(EKeys::RightShift))
	{
		Movement->PressSprintToggle();
	}

	// 샌드박스 기능
	if (PC->WasInputKeyJustPressed(EKeys::R))
	{
		RespawnAt(SpawnIndex);
	}
	if (LaneEndNextSpawn == LaneEndToMenu && PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		EnterTrainer();  // 마지막 맵 끝에서 Enter = 메뉴로
		return;
	}
	if (LaneEndNextSpawn >= 0 && PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		RespawnAt(LaneEndNextSpawn);  // 맵 끝에서 Enter = 다음 맵
	}
	// 구역 선택: 1~6 = 레인 (1 = 슬라이드 세 구간 레인), 7~9 = 코스 초급·중급·상급,
	// [ / ] = 이전 / 다음 구역 (레인 안 구간 출발점·테스트 구역 포함 전체 순환)
	const FKey AreaKeys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine};
	const std::vector<int>& Quick = AMovePhysTestMap::Shared().quickSpawns;
	for (int32 i = 0; i < UE_ARRAY_COUNT(AreaKeys) && i < static_cast<int32>(Quick.size()); ++i)
	{
		if (PC->WasInputKeyJustPressed(AreaKeys[i]))
		{
			RespawnAt(Quick[static_cast<size_t>(i)]);
		}
	}
	const int32 AreaCount = AMovePhysTestMap::GetSpawnPoints().Num();
	if (PC->WasInputKeyJustPressed(EKeys::RightBracket))
	{
		RespawnAt((SpawnIndex + 1) % AreaCount);
	}
	if (PC->WasInputKeyJustPressed(EKeys::LeftBracket))
	{
		RespawnAt((SpawnIndex + AreaCount - 1) % AreaCount);
	}
	if (PC->WasInputKeyJustPressed(EKeys::V))
	{
		bThirdPerson = !bThirdPerson;
		SaveSettings();
	}
	if (PC->WasInputKeyJustPressed(EKeys::T))
	{
		Movement->TimeScale = Movement->TimeScale == 1.0f ? 0.25f : 1.0f;
	}
	if (PC->WasInputKeyJustPressed(EKeys::P))
	{
		Movement->bPaused = !Movement->bPaused;
	}
	if (PC->WasInputKeyJustPressed(EKeys::F2))
	{
		// 끝(240Hz)에서 누르면 처음(60Hz)으로
		ChangeTickRate(TickRateIndex + 1 < TickRateCount ? 1 : -TickRateIndex);
	}

	// 계속 누르는 입력
	const float Forward = (PC->IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
	const float Right = (PC->IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (PC->IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
	const bool bCrouch = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
	Movement->SetFrameInput(Forward, Right, PC->IsInputKeyDown(EKeys::SpaceBar), bCrouch,
	                        ViewYaw, PC->IsInputKeyDown(EKeys::E));
}

void AMovePhysCharacter::UpdateCamera()
{
	const FRotator ViewRot(ViewPitch, ViewYaw, 0.0);
	const FVector Eye(0.0, 0.0, Movement->GetEyeHeightCm());
	if (bThirdPerson)
	{
		const FVector Offset = -ViewRot.Vector() * ThirdPersonBackU * MovePhysUnits::UnitToCm +
		                       FVector(0.0, 0.0, ThirdPersonUpU * MovePhysUnits::UnitToCm);
		Camera->SetRelativeLocation(Eye + Offset);
	}
	else
	{
		Camera->SetRelativeLocation(Eye);
	}
	Camera->SetWorldRotation(ViewRot);
	if (AController* C = GetController())
	{
		C->SetControlRotation(ViewRot);
	}
}

void AMovePhysCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	RealTime += DeltaSeconds;
	WheelUpFlash = FMath::Max(0.0, WheelUpFlash - DeltaSeconds);
	WheelDownFlash = FMath::Max(0.0, WheelDownFlash - DeltaSeconds);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) WheelUpFlash = 0.15;
		if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) WheelDownFlash = 0.15;
		if (PC->WasInputKeyJustPressed(EKeys::F3))
		{
			bHelpOpen = !bHelpOpen;  // 왼쪽 위 메뉴: 키 안내
		}
		FrameEvents.clear();
		PollKeyEvents(PC, FrameEvents);
		UpdateMouseDirection(PC, FrameEvents);
		// Esc (또는 F8) = 설정 메뉴. 어느 화면에서든 열린다. 열려 있는 동안 키는 메뉴 조작에만 쓴다
		if (PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::F8))
		{
			SetMenuOpen(!bMenuOpen);
		}
		else if (bMenuOpen)
		{
			HandleMenuKeys(PC, DeltaSeconds);
		}
		if (bMenuOpen)
		{
			Movement->SetFrameInput(0.0f, 0.0f, false, false, ViewYaw);  // 메뉴 중에는 이동 입력 없음
		}
		else if (bMainScreen)
		{
			HandleMainKeys(PC);
		}
		else if (bTrainerMode)
		{
			HandleTrainerKeys(PC);
		}
		else
		{
			HandleKeys(PC, DeltaSeconds);
		}
	}
	UpdateCamera();

	// 지금 어느 가이드맵에 있는가 (위치 기준)
	if (const movephys::Player* P = Movement->GetPlayer())
	{
		CurrentGuide = AMovePhysTestMap::Shared().guideAt(P->pos);
		// 맵 맨 끝 (하늘색 띠) 에 서 있으면: R = 처음부터, Enter = 다음 맵
		const game::TestMap& Map = AMovePhysTestMap::Shared();
		const std::vector<int>& Quick = Map.quickSpawns;
		LaneEndNextSpawn = -1;
		for (int32 i = 0; i < static_cast<int32>(Map.ends.size()); ++i)
		{
			const game::LaneEnd& E = Map.ends[static_cast<size_t>(i)];
			if (LaneEndNextSpawn == -1 && !bTrainerMode && P->onGround && game::inBox(E.box, P->pos) &&
			    !Quick.empty())
			{
				const int32 Next = E.quick + 1;
				LaneEndNextSpawn = Next < static_cast<int32>(Quick.size()) ? Quick[static_cast<size_t>(Next)] : LaneEndToMenu;
			}
		}
	}

	// 3인칭: 충돌 박스와 속도 방향 표시
	if (bThirdPerson)
	{
		if (const movephys::Player* P = Movement->GetPlayer())
		{
			const movephys::MovementConfig& Cfg = Movement->GetConfig();
			const double H = P->height(Cfg) * MovePhysUnits::UnitToCm;
			const double Hw = Cfg.hullHalfWidth * MovePhysUnits::UnitToCm;
			const FVector Center = GetActorLocation() + FVector(0.0, 0.0, H * 0.5);
			const FColor Color = P->onZipline() ? FColor::Blue
			                     : P->sliding   ? FColor::Orange
			                                    : (P->onGround ? FColor::White : FColor::Cyan);
			DrawDebugBox(GetWorld(), Center, FVector(Hw, Hw, H * 0.5), Color, false, -1.0f, 0, 1.5f);
			DrawDebugLine(GetWorld(), Center, Center + MovePhysUnits::ToUnreal(P->vel) * 0.25, FColor::Red, false, -1.0f, 0, 2.0f);
		}
	}
}
