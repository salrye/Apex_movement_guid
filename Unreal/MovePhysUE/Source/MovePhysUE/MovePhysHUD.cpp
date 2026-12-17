#include "MovePhysHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "MovePhysCharacter.h"
#include "MovePhysKo.h"
#include "MovePhysMovementComponent.h"
#include "MovePhysUnits.h"
#include "MovePhysTestMap.h"
#include "GameFramework/PlayerController.h"
#include "map.hpp"

namespace
{
	FString ToFString(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

	FLinearColor ToLinear(const game::Rgba& C) { return FLinearColor(FColor(C.r, C.g, C.b, C.a)); }

	/// 무빙별 색 (raylib 샌드박스와 같은 계열)
	FLinearColor MoveColor(game::Move M)
	{
		switch (M)
		{
		case game::Move::Slide: return FLinearColor(1.0f, 0.6f, 0.1f);
		case game::Move::SlideJump: return FLinearColor(1.0f, 0.8f, 0.1f);
		case game::Move::JumpSlide: return FLinearColor(1.0f, 0.67f, 0.35f);
		case game::Move::AirStrafe: return FLinearColor(0.4f, 0.75f, 1.0f);
		case game::Move::BunnyHop: return FLinearColor(0.3f, 0.9f, 0.4f);
		case game::Move::WallBounce: return FLinearColor(0.9f, 0.47f, 0.9f);
		case game::Move::ZipJump: return FLinearColor(0.35f, 0.78f, 0.94f);
		case game::Move::VerticalZip: return FLinearColor(0.47f, 0.9f, 0.78f);
		case game::Move::ZipSuperJump: return FLinearColor(1.0f, 0.94f, 0.47f);
		case game::Move::TapStrafe: return FLinearColor(1.0f, 0.45f, 0.45f);
		default: return FLinearColor(0.8f, 0.8f, 0.8f);
		}
	}

	const game::MoveGuide& GuideFor(game::Move M) { return game::moveGuides()[game::index(M)]; }
}

namespace
{
	const TCHAR* StateText(const movephys::Player& P)
	{
		if (P.onZipline()) return P.zipVertical ? TEXT("집라인 (수직)") : TEXT("집라인");
		if (P.sliding) return TEXT("슬라이드");
		if (!P.onGround) return P.crouched ? TEXT("공중 (웅크림)") : TEXT("공중");
		return P.crouched ? TEXT("웅크림") : TEXT("지면");
	}

	FLinearColor StateColor(const movephys::Player& P)
	{
		if (P.onZipline()) return FLinearColor(0.25f, 0.65f, 0.85f);
		if (P.sliding) return FLinearColor(1.0f, 0.6f, 0.1f);
		if (!P.onGround) return FLinearColor(0.4f, 0.75f, 1.0f);
		return P.crouched ? FLinearColor::Yellow : FLinearColor(0.85f, 0.85f, 0.85f);
	}
}

void AMovePhysHUD::DrawHUD()
{
	Super::DrawHUD();

	// 늘 조명 켠 화면으로 (언리얼 디버그 키 등으로 조명 끄기 / 와이어프레임이 되어도 되돌린다)
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		if (Viewport->ViewModeIndex != VMI_Lit)
		{
			Viewport->ViewModeIndex = VMI_Lit;
		}
	}

	const AMovePhysCharacter* Pawn = Cast<AMovePhysCharacter>(GetOwningPawn());
	if (!Pawn || !Canvas || !Pawn->GetMovePhys())
	{
		return;
	}
	if (Pawn->IsMainScreen())
	{
		DrawMainScreen(*Pawn);
		if (Pawn->IsMenuOpen())
		{
			DrawMenu(*Pawn, *Pawn->GetMovePhys());
		}
		return;
	}
	if (Pawn->IsTrainerMode())
	{
		DrawTrainer(*Pawn);  // 캐릭터 없이 글자만
		DrawTopLeftMenu(*Pawn);
		if (Pawn->IsMenuOpen())
		{
			DrawMenu(*Pawn, *Pawn->GetMovePhys());
		}
		return;
	}
	const UMovePhysMovementComponent& Movement = *Pawn->GetMovePhys();
	const movephys::Player* P = Movement.GetPlayer();
	if (!P)
	{
		return;
	}
	const movephys::MovementConfig& Cfg = Movement.GetConfig();
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();

	// 왼쪽 맨 위는 F3 메뉴 자리 → 속도·상태는 그 아래부터
	const float Top = 46.0f;
	const double Speed = P->speed2D();
	DrawText(FString::Printf(TEXT("%.0f u/s"), Speed), FLinearColor::White, 24, Top, Big, 2.0f);
	DrawText(FString::Printf(TEXT("%.1f km/h    최고 %.0f u/s"), Speed * 0.0254 * 3.6, Movement.GetPeakSpeed()),
	         FLinearColor(0.8f, 0.8f, 0.8f), 24, Top + 54, Small, 1.4f);
	DrawText(StateText(*P), StateColor(*P), 24, Top + 80, Big, 1.3f);
	if (P->sprinting)
	{
		DrawText(TEXT("달리기"), FLinearColor::Green, 220, Top + 84, Big, 1.0f);
	}
	if (Movement.GetWallJumpFlash() > 0.0)
	{
		DrawText(TEXT("벽 점프"), FLinearColor(1.0f, 0.4f, 0.8f), 320, Top + 84, Big, 1.0f);
	}

	// 슬라이드 부스트
	const float BarW = 220.0f;
	if (P->slideBoostTimer <= 0.0)
	{
		DrawRect(FLinearColor::Green, 24, Top + 120, BarW, 8);
		DrawText(TEXT("슬라이드 부스트 준비됨"), FLinearColor::Green, 24, Top + 132, Small, 1.2f);
	}
	else
	{
		const float Ready = static_cast<float>(1.0 - P->slideBoostTimer / Cfg.slideBoostCooldown);
		DrawRect(FLinearColor(0.25f, 0.25f, 0.25f), 24, Top + 120, BarW, 8);
		DrawRect(FLinearColor(1.0f, 0.6f, 0.1f), 24, Top + 120, BarW * Ready, 8);
		DrawText(FString::Printf(TEXT("슬라이드 부스트 %.1f초"), P->slideBoostTimer), FLinearColor(1.0f, 0.6f, 0.1f), 24, Top + 132, Small, 1.2f);
	}
	DrawText(FString::Printf(TEXT("위치 %.0f %.0f %.0f u   구역: %s"), P->pos.x, P->pos.y, P->pos.z, *MovePhysKo::Text(TCHAR_TO_UTF8(*Pawn->GetAreaName()))),
	         FLinearColor(0.6f, 0.6f, 0.6f), 24, Top + 156, Small, 1.2f);

	// 오른쪽 위: 물리 틱, 상태 표시
	const float Rx = Canvas->ClipX - 300.0f;
	DrawText(FString::Printf(TEXT("물리 %.0f Hz (F2)"), Movement.GetTickRate()), FLinearColor(0.6f, 0.6f, 0.6f), Rx, 20, Small, 1.3f);
	float FlagY = 44.0f;
	if (Movement.bPaused)
	{
		DrawText(TEXT("일시정지"), FLinearColor::Red, Rx, FlagY, Small, 1.5f);
		FlagY += 26.0f;
	}
	if (Movement.TimeScale != 1.0f)
	{
		DrawText(TEXT("슬로 x0.25"), FLinearColor(1.0f, 0.6f, 0.1f), Rx, FlagY, Small, 1.5f);
		FlagY += 26.0f;
	}
	if (Pawn->IsThirdPerson())
	{
		DrawText(TEXT("3인칭"), FLinearColor(0.4f, 0.75f, 1.0f), Rx, FlagY, Small, 1.5f);
	}

	// 조준점
	if (!Pawn->IsThirdPerson())
	{
		DrawRect(FLinearColor::White, Canvas->ClipX * 0.5f - 2.0f, Canvas->ClipY * 0.5f - 2.0f, 4.0f, 4.0f);
	}
	// 집라인을 잡을 수 있는 위치면 안내
	if (Movement.CanGrabZipline())
	{
		DrawCenteredText(TEXT("[E] 집라인 잡기"), FLinearColor::Yellow, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 40.0f, Big, 1.2f);
	}

	// 맵 맨 끝 (하늘색 띠): 처음부터 / 다음 맵
	const int32 NextSpawn = Pawn->GetLaneEndNextSpawn();
	const TArray<FMovePhysSpawnPoint> Spawns = AMovePhysTestMap::GetSpawnPoints();
	const bool bToMenu = NextSpawn == AMovePhysCharacter::LaneEndToMenu;
	if (Spawns.IsValidIndex(NextSpawn) || bToMenu)
	{
		const FString EnterText = bToMenu ? FString(TEXT("Enter  메뉴로 (마지막 맵)"))
		                                  : FString::Printf(TEXT("Enter  다음 맵: %s"),
		                                                    *MovePhysKo::Text(TCHAR_TO_UTF8(*Spawns[NextSpawn].Name)));
		const float Cx = Canvas->ClipX * 0.5f;
		const float Py = Canvas->ClipY * 0.5f + 90.0f;
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), Cx - 330.0f, Py - 10.0f, 660.0f, 104.0f);
		DrawCenteredText(TEXT("도착!"), FLinearColor(1.0f, 0.85f, 0.25f), Cx, Py, Big, 1.6f);
		DrawCenteredText(TEXT("R  처음부터 다시"), FLinearColor::White, Cx, Py + 40.0f, Small, 1.4f);
		DrawCenteredText(EnterText, FLinearColor(0.5f, 1.0f, 0.6f), Cx, Py + 66.0f, Small, 1.4f);
	}

	DrawSpeedGraph(Movement, 24.0f, Canvas->ClipY - 150.0f, 420.0f, 126.0f);
	DrawCommandBar(*Pawn, Movement);  // 위쪽: 기술 이름 [커맨드] + 그 아래 실제로 누른 키
	DrawJudgement(*Pawn, Movement);
	DrawInputWindow(*Pawn);
	DrawTopLeftMenu(*Pawn);  // F3: 키 안내 (항상 보이던 조작법 상자 대신)
	if (Pawn->IsMenuOpen())
	{
		DrawMenu(*Pawn, Movement);
	}
}

void AMovePhysHUD::DrawCenteredText(const FString& Text, const FLinearColor& Color, float CenterX, float Y, UFont* Font, float Scale)
{
	float W = 0.0f;
	float H = 0.0f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, Color, CenterX - W * 0.5f, Y, Font, Scale);
}

void AMovePhysHUD::DrawKey(float X, float Y, float W, float H, const FString& Label, bool bDown, const FString& Sub,
                           const FLinearColor& OnColor)
{
	UFont* Small = GEngine->GetSmallFont();
	DrawRect(bDown ? OnColor : FLinearColor(0.08f, 0.09f, 0.11f, 0.85f), X, Y, W, H);
	const FLinearColor Edge = bDown ? FLinearColor::White : FLinearColor(0.35f, 0.37f, 0.43f);
	DrawLine(X, Y, X + W, Y, Edge, 2.0f);
	DrawLine(X, Y + H, X + W, Y + H, Edge, 2.0f);
	DrawLine(X, Y, X, Y + H, Edge, 2.0f);
	DrawLine(X + W, Y, X + W, Y + H, Edge, 2.0f);
	const FLinearColor TextColor = bDown ? FLinearColor::White : FLinearColor(0.75f, 0.75f, 0.75f);
	DrawCenteredText(Label, TextColor, X + W * 0.5f, Sub.IsEmpty() ? Y + H * 0.5f - 9.0f : Y + 5.0f, Small, 1.3f);
	if (!Sub.IsEmpty())
	{
		DrawCenteredText(Sub, bDown ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f), X + W * 0.5f, Y + H - 17.0f, Small, 0.95f);
	}
}

void AMovePhysHUD::DrawInputWindow(const AMovePhysCharacter& Pawn)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	UFont* Small = GEngine->GetSmallFont();
	const movephys::Player* P = Pawn.GetMovePhys()->GetPlayer();
	const bool bSprinting = P && P->sprinting;
	const bool bSliding = P && P->sliding;

	constexpr float K = 50.0f;   // 키 한 칸
	constexpr float G = 6.0f;    // 간격
	constexpr float WheelW = 100.0f;
	constexpr float PanelW = 3 * (K + G) + WheelW + 24.0f;
	constexpr float HistoryH = 6 * 18.0f + 30.0f;
	constexpr float PanelH = 3 * (K + G) + 40.0f + HistoryH + 40.0f;
	const float X0 = Canvas->ClipX - PanelW - 16.0f;
	const float Y0 = Canvas->ClipY - PanelH - 16.0f;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), X0, Y0, PanelW, PanelH);
	DrawText(TEXT("입력"), FLinearColor(0.6f, 0.6f, 0.6f), X0 + 12, Y0 + 8, Small, 1.2f);

	const float X = X0 + 12.0f;
	const float Y = Y0 + 32.0f;
	const float WheelX = X + 3 * (K + G);
	DrawKey(X + (K + G), Y, K, K, TEXT("W"), PC->IsInputKeyDown(EKeys::W));
	const bool bZip = P && P->onZipline();
	DrawKey(X + 2 * (K + G), Y, K, K, TEXT("E"), PC->IsInputKeyDown(EKeys::E), bZip ? TEXT("줄") : TEXT("사용"),
	        bZip ? FLinearColor(0.25f, 0.65f, 0.85f) : FLinearColor(0.2f, 0.6f, 0.3f));
	DrawKey(WheelX, Y, WheelW, K, TEXT("Wheel up"), Pawn.IsWheelUpLit(), TEXT("전진"));
	DrawKey(X, Y + (K + G), K, K, TEXT("A"), PC->IsInputKeyDown(EKeys::A));
	DrawKey(X + (K + G), Y + (K + G), K, K, TEXT("S"), PC->IsInputKeyDown(EKeys::S));
	DrawKey(X + 2 * (K + G), Y + (K + G), K, K, TEXT("D"), PC->IsInputKeyDown(EKeys::D));
	DrawKey(WheelX, Y + (K + G), WheelW, K, TEXT("Wheel dn"), Pawn.IsWheelDownLit(), TEXT("점프"));

	// Shift 는 토글: 켜져 있으면(달리는 중) 초록, 손으로 누르는 순간은 노란 테두리
	const float Row3 = Y + 2 * (K + G);
	DrawKey(X, Row3, 72, K, TEXT("Shift"), bSprinting, bSprinting ? TEXT("달리기 켜짐") : TEXT("달리기 꺼짐"));
	if (PC->IsInputKeyDown(EKeys::LeftShift))
	{
		DrawLine(X, Row3 - 2, X + 72, Row3 - 2, FLinearColor::Yellow, 3.0f);
	}
	DrawKey(X + 72 + G, Row3, 66, K, TEXT("Ctrl"), PC->IsInputKeyDown(EKeys::LeftControl), bSliding ? TEXT("슬라이드") : TEXT("웅크리기"),
	        bSliding ? FLinearColor(0.85f, 0.5f, 0.15f) : FLinearColor(0.2f, 0.6f, 0.3f));
	const float SpaceX = X + 72 + 66 + 2 * G;
	DrawKey(SpaceX, Row3, WheelX + WheelW - SpaceX, K, TEXT("Space"), PC->IsInputKeyDown(EKeys::SpaceBar), TEXT("점프"));

	// 마우스 좌우 회전 막대 (에어 스트레이프 때 A/D 와 같은 방향인지 확인)
	const float BarY = Row3 + K + 12.0f;
	const float BarW = WheelX + WheelW - X;
	const float Cx = X + BarW * 0.5f;
	DrawRect(FLinearColor(0.08f, 0.09f, 0.11f, 0.85f), X, BarY, BarW, 10);
	const float Turn = FMath::Clamp(static_cast<float>(Pawn.GetMouseTurn()) * 4.0f, -BarW * 0.5f, BarW * 0.5f);
	DrawRect(FLinearColor(0.4f, 0.75f, 1.0f), Turn < 0 ? Cx + Turn : Cx, BarY, FMath::Abs(Turn), 10);
	DrawLine(Cx, BarY - 2, Cx, BarY + 12, FLinearColor::White);
	DrawText(TEXT("마우스 L"), FLinearColor(0.5f, 0.5f, 0.5f), X, BarY + 12, Small, 0.95f);
	DrawText(TEXT("마우스 R"), FLinearColor(0.5f, 0.5f, 0.5f), X + BarW - 48, BarY + 12, Small, 0.95f);

	// 최근 입력 순서: 위가 최신. 오른쪽 숫자 = 바로 앞 입력과의 간격(초)
	const float Hy = BarY + 36.0f;
	DrawText(TEXT("최근 입력  (앞 입력과의 간격)"), FLinearColor(0.6f, 0.6f, 0.6f), X, Hy, Small, 1.05f);
	const auto& Entries = Pawn.GetInputLog().entries();
	const double Now = Pawn.GetRealTime();
	int32 Row = 0;
	for (int32 i = static_cast<int32>(Entries.size()) - 1; i >= 0 && Row < 6; --i, ++Row)
	{
		const game::InputPress& E = Entries[static_cast<size_t>(i)];
		const double Age = Now - E.time;
		const float Alpha = static_cast<float>(FMath::Clamp(1.0 - (Age - 3.0) / 3.0, 0.25, 1.0));
		const FString KeyName = UTF8_TO_TCHAR(E.key);
		const float Ry = Hy + 22.0f + Row * 18.0f;
		DrawText(KeyName, FLinearColor(1.0f, 1.0f, 1.0f, Alpha), X + 8, Ry, Small, 1.15f);
		if (i > 0)
		{
			const double Gap = E.time - Entries[static_cast<size_t>(i - 1)].time;
			DrawText(FString::Printf(TEXT("+%.2f초"), Gap), FLinearColor(0.6f, 0.85f, 1.0f, Alpha), X + 120, Ry, Small, 1.15f);
		}
		DrawText(FString::Printf(TEXT("%.1f초 전"), Age), FLinearColor(0.5f, 0.5f, 0.5f, Alpha), X + 200, Ry, Small, 1.0f);
	}
}

void AMovePhysHUD::DrawGuidePanel(const AMovePhysCharacter& Pawn)
{
	const int32 GuideIndex = Pawn.GetCurrentGuide();
	const game::TestMap& Map = AMovePhysTestMap::Shared();
	if (GuideIndex < 0 || GuideIndex >= static_cast<int32>(Map.guides.size()))
	{
		return;
	}
	const game::GuideArea& Area = Map.guides[static_cast<size_t>(GuideIndex)];
	const game::MoveGuide& Guide = GuideFor(Area.target);
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();

	const float W = 640.0f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = 16.0f;
	int32 StepCount = 0;
	for (const char* S : Guide.steps)
	{
		if (S && *S) ++StepCount;
	}
	const float H = 70.0f + StepCount * 22.0f + 46.0f;
	DrawRect(FLinearColor(0.05f, 0.06f, 0.08f, 0.8f), X, Y, W, H);
	DrawRect(MoveColor(Area.target), X, Y, 6.0f, H);

	DrawText(FString::Printf(TEXT("가이드 %d/%d"), GuideIndex + 1, static_cast<int32>(Map.guides.size())),
	         FLinearColor(0.6f, 0.6f, 0.6f), X + 18, Y + 10, Small, 1.2f);
	DrawText(MovePhysKo::Text(Area.name), MoveColor(Area.target), X + 18, Y + 28, Big, 1.4f);
	const int32 Success = Pawn.GetTracker().count(Area.target);
	DrawText(FString::Printf(TEXT("성공 %d"), Success), Success > 0 ? FLinearColor::Green : FLinearColor(0.6f, 0.6f, 0.6f),
	         X + W - 130, Y + 34, Small, 1.4f);

	float Sy = Y + 70.0f;
	int32 Step = 1;
	for (const char* S : Guide.steps)
	{
		if (!S || !*S) continue;
		DrawText(FString::Printf(TEXT("%d.  %s"), Step++, *MovePhysKo::Text(S)), FLinearColor::White, X + 22, Sy, Small, 1.3f);
		Sy += 22.0f;
	}
	DrawText(MovePhysKo::Text(Guide.tip), FLinearColor(0.85f, 0.85f, 0.55f), X + 22, Sy + 4, Small, 1.1f);

	// 바닥 색 띠 범례 (형태만 보기에서는 색 띠가 없으므로 숨김)
	if (AMovePhysTestMap::bShapesOnly)
	{
		return;
	}
	const float Ly = Sy + 24.0f;
	struct FLegend { game::Rgba Color; const TCHAR* Text; };
	const FLegend Legend[] = {{game::strip::kSprint, TEXT("달리기")}, {game::strip::kCrouch, TEXT("웅크리기")},
	                          {game::strip::kJump, TEXT("점프")}, {game::strip::kWall, TEXT("벽")}, {game::strip::kGoal, TEXT("도착")}};
	float Lx = X + 22;
	for (const FLegend& L : Legend)
	{
		DrawRect(ToLinear(L.Color), Lx, Ly + 3, 14, 10);
		DrawText(L.Text, FLinearColor(0.7f, 0.7f, 0.7f), Lx + 18, Ly, Small, 1.05f);
		Lx += 100.0f;
	}
}

void AMovePhysHUD::DrawJudgement(const AMovePhysCharacter& Pawn, const UMovePhysMovementComponent& Movement)
{
	const int32 GuideIndex = Pawn.GetCurrentGuide();
	const game::TestMap& Map = AMovePhysTestMap::Shared();
	const game::Move* Target = nullptr;
	if (GuideIndex >= 0 && GuideIndex < static_cast<int32>(Map.guides.size()))
	{
		Target = &Map.guides[static_cast<size_t>(GuideIndex)].target;
	}
	const game::Judgement J = game::judgeLatest(Pawn.GetTracker(), Target, Movement.GetSimTime());
	if (!J.active)
	{
		return;
	}
	UFont* Big = GEngine->GetLargeFont();
	const float Cx = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.5f + 50.0f;
	// 마지막 0.5초 동안 흐려진다
	const float Alpha = static_cast<float>(FMath::Clamp((game::kJudgementTime - J.age) / 0.5, 0.0, 1.0));

	FLinearColor Color = MoveColor(J.event->move);
	Color.A = Alpha;
	DrawCenteredText(MovePhysKo::Event(J.event->text), Color, Cx, Y, Big, 2.0f);

	if (J.onGuide)
	{
		if (J.isTarget)
		{
			DrawCenteredText(TEXT("좋아요!  이 맵의 무빙"), FLinearColor(0.3f, 1.0f, 0.4f, Alpha), Cx, Y + 44.0f, Big, 1.4f);
		}
		else
		{
			const FString Msg = FString::Printf(TEXT("이 맵의 무빙이 아님  -  목표: %s"), *MovePhysKo::Text(GuideFor(J.target).name));
			DrawCenteredText(Msg, FLinearColor(1.0f, 0.55f, 0.2f, Alpha), Cx, Y + 44.0f, Big, 1.2f);
		}
	}
}

void AMovePhysHUD::DrawMenu(const AMovePhysCharacter& Pawn, const UMovePhysMovementComponent& Movement)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const FLinearColor Dim(0.6f, 0.6f, 0.6f);
	const FLinearColor Sel(1.0f, 0.85f, 0.3f);

	// 설정 메뉴: 모든 설정을 여기서 바꾼다 (단축키 F2 / V / T / P / F3 도 그대로 된다)
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	const float RowH = 50.0f;
	const float W = 640.0f;
	const float H = 90.0f + RowH * AMovePhysCharacter::MenuItemCount + 40.0f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(10.0f, (Canvas->ClipY - H) * 0.5f);
	DrawRect(FLinearColor(0.09f, 0.1f, 0.13f, 0.97f), X, Y, W, H);
	DrawText(TEXT("설정  (Esc)"), FLinearColor::White, X + 24, Y + 18, Big, 1.6f);

	const int32 Selection = Pawn.GetMenuSelection();
	auto Row = [&](int32 Item, const FString& Label, const FString& Value, const FString& Sub)
	{
		const float RowY = Y + 76.0f + RowH * Item;
		const bool bSel = Selection == Item;
		if (bSel)
		{
			DrawRect(FLinearColor(0.2f, 0.22f, 0.3f, 1.0f), X + 16, RowY - 6, W - 32, RowH - 4);
			DrawText(TEXT(">"), Sel, X + 22, RowY + 2, Big, 1.2f);
		}
		DrawText(Label, bSel ? FLinearColor::White : Dim, X + 46, RowY, Small, 1.35f);
		if (!Value.IsEmpty())
		{
			DrawText(FString::Printf(TEXT("<  %s  >"), *Value), bSel ? Sel : FLinearColor::White, X + 400, RowY, Big, 1.15f);
		}
		if (!Sub.IsEmpty())
		{
			DrawText(Sub, Dim, X + 46, RowY + 22, Small, 1.0f);
		}
	};
	auto OnOff = [](bool b) { return FString(b ? TEXT("켜짐") : TEXT("꺼짐")); };

	const float Sens = Pawn.Sensitivity;
	Row(AMovePhysCharacter::MenuSensitivity, TEXT("마우스 감도 (에이펙스 기준)"), FString::Printf(TEXT("%.2f"), Sens),
	    FString::Printf(TEXT("%.4f도 / 카운트   (Shift = x10)"), AMovePhysCharacter::DegPerCount * Sens));
	Row(AMovePhysCharacter::MenuTickRate, TEXT("물리 틱 속도"), FString::Printf(TEXT("%.0f Hz"), Movement.GetTickRate()),
	    TEXT("60 / 120 / 144 / 200 / 240   (단축키 F2)"));
	Row(AMovePhysCharacter::MenuThirdPerson, TEXT("3인칭 시점"), OnOff(Pawn.IsThirdPerson()), TEXT("단축키 V"));
	Row(AMovePhysCharacter::MenuSlowMo, TEXT("슬로 모션 x0.25"), OnOff(Movement.TimeScale != 1.0f), TEXT("단축키 T"));
	Row(AMovePhysCharacter::MenuPause, TEXT("일시정지"), OnOff(Pawn.IsPausedAfterMenu()), TEXT("메뉴를 닫은 뒤 상태   (단축키 P)"));
	Row(AMovePhysCharacter::MenuHelp, TEXT("키 안내 창"), OnOff(Pawn.IsHelpOpen()), TEXT("단축키 F3"));
	Row(AMovePhysCharacter::MenuResume, TEXT("계속하기"), FString(), TEXT("Enter / Space"));
	Row(AMovePhysCharacter::MenuMainScreen, TEXT("메인 화면으로"), FString(), TEXT("무빙 트레이너 / 자유 연습 선택"));
	Row(AMovePhysCharacter::MenuQuit, TEXT("게임 종료"), FString(), FString());

	DrawText(TEXT("위/아래: 선택    왼쪽/오른쪽, 휠, Enter: 변경    Esc: 닫기"), Dim, X + 24, Y + H - 30, Small, 1.1f);
}

void AMovePhysHUD::DrawMainScreen(const AMovePhysCharacter& Pawn)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const FLinearColor Dim(0.6f, 0.6f, 0.6f);
	const FLinearColor Sel(1.0f, 0.85f, 0.3f);
	DrawRect(FLinearColor(0.07f, 0.08f, 0.1f, 1.0f), 0, 0, Canvas->ClipX, Canvas->ClipY);

	const float Cx = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.22f;
	DrawCenteredText(TEXT("Apex Movement Guide"), FLinearColor::White, Cx, Y, Big, 2.6f);
	DrawCenteredText(TEXT("에이펙스 무빙 연습"), Dim, Cx, Y + 64.0f, Small, 1.5f);

	struct FItem
	{
		const TCHAR* Name;
		const TCHAR* Sub;
	};
	static const FItem Items[] = {
		{TEXT("무빙 트레이너"), TEXT("무빙별 커맨드(키 순서와 타이밍)를 보고 연습 → 맵 테스트")},
		{TEXT("자유 연습"), TEXT("통합맵에서 자유롭게: 숫자 키 1-9 로 레인·코스 이동")},
		{TEXT("설정"), TEXT("마우스 감도, 물리 틱 속도, 3인칭 ...  (게임 중에는 Esc)")},
		{TEXT("종료"), TEXT("")},
	};
	const float ItemW = 560.0f;
	const float ItemH = 70.0f;
	float RowY = Y + 140.0f;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Items); ++i)
	{
		const bool bSel = Pawn.GetMainSelection() == i;
		DrawRect(bSel ? FLinearColor(0.2f, 0.22f, 0.3f, 1.0f) : FLinearColor(0.11f, 0.12f, 0.15f, 1.0f), Cx - ItemW * 0.5f,
		         RowY, ItemW, ItemH - 10.0f);
		DrawCenteredText(Items[i].Name, bSel ? Sel : FLinearColor::White, Cx, RowY + 6.0f, Big, 1.4f);
		if (Items[i].Sub[0] != 0)
		{
			DrawCenteredText(Items[i].Sub, Dim, Cx, RowY + 36.0f, Small, 1.05f);
		}
		RowY += ItemH;
	}
	DrawCenteredText(TEXT("위/아래 (W/S): 선택     Enter: 시작"), Dim, Cx, Canvas->ClipY - 50.0f, Small, 1.25f);
}

void AMovePhysHUD::DrawSpeedGraph(const UMovePhysMovementComponent& Movement, float X, float Y, float W, float H)
{
	TArray<float> Samples;
	Movement.GetSpeedHistory(Samples);
	float Top = 600.0f;
	for (float S : Samples)
	{
		Top = FMath::Max(Top, S * 1.1f);
	}
	auto YOf = [&](double V) { return Y + H - static_cast<float>(V) / Top * H; };

	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), X, Y, W, H);
	const movephys::MovementConfig& Cfg = Movement.GetConfig();
	DrawLine(X, YOf(Cfg.walkSpeed), X + W, YOf(Cfg.walkSpeed), FLinearColor(0.5f, 0.5f, 0.5f, 0.6f));
	DrawLine(X, YOf(Cfg.sprintSpeed), X + W, YOf(Cfg.sprintSpeed), FLinearColor(0.8f, 0.8f, 0.45f, 0.6f));
	for (int32 i = 1; i < Samples.Num(); ++i)
	{
		const float Xa = X + W * (i - 1) / (Samples.Num() - 1);
		const float Xb = X + W * i / (Samples.Num() - 1);
		DrawLine(Xa, YOf(Samples[i - 1]), Xb, YOf(Samples[i]), FLinearColor::Green, 2.0f);
	}
	DrawText(TEXT("속도 (최근 5초)"), FLinearColor(0.8f, 0.8f, 0.8f), X + 6, Y + 4, GEngine->GetSmallFont(), 1.1f);
}

void AMovePhysHUD::DrawTopLeftMenu(const AMovePhysCharacter& Pawn)
{
	UFont* Small = GEngine->GetSmallFont();
	const bool bOpen = Pawn.IsHelpOpen();
	DrawRect(bOpen ? FLinearColor(0.25f, 0.3f, 0.45f, 0.95f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 12, 8, 150, 28);
	DrawText(bOpen ? TEXT("F3  메뉴  (닫기)") : TEXT("F3  메뉴"), FLinearColor::White, 22, 13, Small, 1.2f);
	if (!bOpen)
	{
		return;
	}
	static const TCHAR* TrainerLines[] = {
		TEXT("트레이너"),
		TEXT("Up / Down (W / S)   목록에서 선택"),
		TEXT("Enter               다음 단계 (커맨드 > 맵 테스트)"),
		TEXT("Backspace           목록으로 / 목록에서는 메인 화면으로"),
		TEXT("Esc / F8            설정 메뉴"),
		TEXT(""),
		TEXT("커맨드 키           W A S D, Shift, Ctrl, Space"),
		TEXT("                    Wheel up = 전진 한 번, Wheel dn = 점프"),
		TEXT("                    Mouse L / R = 마우스를 왼쪽 / 오른쪽으로 돌리기"),
		TEXT("F3                  이 메뉴 닫기"),
	};
	static const TCHAR* MapLines[] = {
		TEXT("맵 테스트"),
		TEXT("WASD / Wheel up     이동 (휠 = 1틱 전진)"),
		TEXT("Mouse               시점"),
		TEXT("Shift               달리기 켜기/끄기 (W 다음에)"),
		TEXT("Space / Wheel dn    점프 (휠 = 버니합)"),
		TEXT("Ctrl                웅크리기 / 슬라이드"),
		TEXT("E                   집라인 잡기 (Space 뛰어내리기, Ctrl 떨어지기)"),
		TEXT("1-6                 레인: 1 슬라이드·슬라이드 점프·점프 슬라이드  2 에어 스트레이프  3 버니합"),
		TEXT("                    4 월 바운스  5 수직 집라인  6 집라인 슈퍼 점프"),
		TEXT("7-9                 코스: 초급 / 중급 / 상급"),
		TEXT("[ / ]               이전 / 다음 구역 (레인 안 구간 출발점 포함)"),
		TEXT("R                   여기서 다시 시작"),
		TEXT("Enter               (맵 끝 하늘색 띠에서) 다음 맵 / 마지막 맵이면 메뉴로"),
		TEXT("V / T / P           3인칭 / 슬로 x0.25 / 일시정지"),
		TEXT("F2                  물리 틱 속도"),
		TEXT("Esc / F8            설정 메뉴 (모든 설정, 메인 화면, 종료)"),
		TEXT("Backspace           트레이너로"),
		TEXT("F3                  이 메뉴 닫기"),
	};
	const bool bTrainer = Pawn.IsTrainerMode();
	const TCHAR* const* Lines = bTrainer ? TrainerLines : MapLines;
	const int32 Count = bTrainer ? UE_ARRAY_COUNT(TrainerLines) : UE_ARRAY_COUNT(MapLines);
	const float LineH = 20.0f;
	DrawRect(FLinearColor(0.05f, 0.06f, 0.09f, 0.95f), 12, 40, 700, Count * LineH + 20);
	for (int32 i = 0; i < Count; ++i)
	{
		// "키   설명" → 키 칸 / 설명 칸 (글꼴 폭이 달라서 공백으로는 줄이 안 맞는다)
		const FString Line = Lines[i];
		const float Ly = 50 + i * LineH;
		const int32 Gap = Line.Find(TEXT("  "));
		if (i == 0 || Gap == INDEX_NONE)
		{
			DrawText(Line, i == 0 ? FLinearColor(1.0f, 0.85f, 0.3f) : FLinearColor(0.92f, 0.92f, 0.92f), 24, Ly, Small, 1.1f);
			continue;
		}
		const FString KeyPart = Line.Left(Gap).TrimStartAndEnd();
		const FString Desc = Line.Mid(Gap).TrimStartAndEnd();
		if (!KeyPart.IsEmpty())
		{
			DrawText(KeyPart, FLinearColor(0.55f, 0.85f, 1.0f), 24, Ly, Small, 1.1f);
		}
		DrawText(Desc, FLinearColor(0.92f, 0.92f, 0.92f), 190, Ly, Small, 1.1f);
	}
}
// ===========================================================================
// 트레이너 화면 (목록 → 커맨드). 월드는 가리고 글자만 그린다
// ===========================================================================

namespace
{
	const FLinearColor Dim(0.6f, 0.6f, 0.6f);
	const FLinearColor Good(0.3f, 1.0f, 0.4f);
	const FLinearColor Bad(1.0f, 0.35f, 0.3f);
	const FLinearColor Warn(1.0f, 0.65f, 0.2f);
	const FLinearColor Highlight(1.0f, 0.85f, 0.3f);

	int32 Ticks(double Seconds, double TickRate) { return static_cast<int32>(FMath::RoundToDouble(Seconds * TickRate)); }
}

void AMovePhysHUD::DrawTrainer(const AMovePhysCharacter& Pawn)
{
	DrawRect(FLinearColor(0.03f, 0.035f, 0.05f, 1.0f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	const game::Trainer& T = Pawn.GetTrainer();
	if (T.combos().empty())
	{
		return;
	}
	switch (T.screen())
	{
	case game::Trainer::Screen::Menu: DrawTrainerMenu(T); break;
	case game::Trainer::Screen::Command: DrawTrainerCommand(Pawn, T); break;
	}
}

void AMovePhysHUD::DrawTrainerMenu(const game::Trainer& T)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const float X = 80.0f;
	const float Y = 50.0f;
	const float W = Canvas->ClipX - 2.0f * X;
	DrawText(TEXT("무빙 트레이너"), FLinearColor::White, X, Y, Big, 2.2f);
	DrawText(TEXT("1  커맨드: 키 순서와 타이밍 보기, 순서 연습     >     2  맵 테스트: 캐릭터로 직접"),
	         Dim, X, Y + 60, Small, 1.35f);

	// 난이도 머리글 (초급 / 중급 / 상급) + 칸. 화면 높이에 맞춰 칸 높이를 줄인다
	const float HeaderH = 30.0f;
	const float ListTop = Y + 100.0f;
	const float Avail = Canvas->ClipY - 70.0f - ListTop - 3.0f * HeaderH;
	const float RowH = FMath::Clamp(Avail / static_cast<float>(FMath::Max<size_t>(T.menuItemCount(), 1)), 34.0f, 60.0f);
	const float NameScale = RowH >= 50.0f ? 1.35f : 1.15f;
	// 화면에 다 안 들어가면 목록을 스크롤한다 (선택한 칸이 늘 보이게)
	const float ListBottom = Canvas->ClipY - 60.0f;
	float Total = 0.0f;
	float SelBottom = 0.0f;
	{
		bool bTier = false;
		game::Tier Prev = game::Tier::Beginner;
		for (size_t i = 0; i < T.menuItemCount(); ++i)
		{
			if (i < T.combos().size() && (!bTier || T.combos()[i].tier != Prev))
			{
				bTier = true;
				Prev = T.combos()[i].tier;
				Total += HeaderH;
			}
			Total += RowH;
			if (T.selection() == i)
			{
				SelBottom = Total;
			}
		}
	}
	const float ViewH = ListBottom - ListTop;
	const float Scroll = Total <= ViewH ? 0.0f : FMath::Clamp(SelBottom - ViewH + RowH, 0.0f, Total - ViewH);
	auto Visible = [&](float Top, float H) { return Top >= ListTop - 1.0f && Top + H <= ListBottom + 1.0f; };
	if (Scroll > 0.0f)
	{
		DrawText(TEXT("위에 더 있음 (위 화살표)"), Dim, X + W - 220, ListTop - 24, Small, 1.1f);
	}
	if (Total - Scroll > ViewH + 1.0f)
	{
		DrawText(TEXT("아래에 더 있음 (아래 화살표)"), Dim, X + W - 220, ListBottom - 4, Small, 1.1f);
	}

	float RowY = ListTop - Scroll;
	bool bHasTier = false;
	game::Tier LastTier = game::Tier::Beginner;
	for (size_t i = 0; i < T.menuItemCount(); ++i)
	{
		if (i < T.combos().size() && (!bHasTier || T.combos()[i].tier != LastTier))
		{
			bHasTier = true;
			LastTier = T.combos()[i].tier;
			if (!Visible(RowY, HeaderH))
			{
				RowY += HeaderH;
			}
			else
			{
				DrawRect(FLinearColor(0.3f, 0.32f, 0.4f, 1.0f), X - 10, RowY + HeaderH * 0.5f + 2, W + 20, 1.5f);
				const FLinearColor TierColor = LastTier == game::Tier::Beginner       ? FLinearColor(0.45f, 0.85f, 0.5f)
				                               : LastTier == game::Tier::Intermediate ? FLinearColor(1.0f, 0.75f, 0.3f)
				                                                                      : FLinearColor(1.0f, 0.4f, 0.4f);
				DrawRect(FLinearColor(0.04f, 0.05f, 0.07f, 1.0f), X - 4, RowY + 2, 150, HeaderH - 6);
				DrawText(MovePhysKo::Text(game::tierName(LastTier)), TierColor, X + 4, RowY + 4, Small, 1.25f);
				RowY += HeaderH;
			}
		}
		if (!Visible(RowY, RowH))
		{
			RowY += RowH;
			continue;
		}
		const bool bSel = T.selection() == i;
		if (bSel)
		{
			DrawRect(FLinearColor(0.16f, 0.18f, 0.25f, 1.0f), X - 10, RowY - 3, W + 20, RowH - 3);
			DrawText(TEXT(">"), Highlight, X, RowY + 2, Big, 1.1f);
		}
		if (i < T.combos().size())
		{
			const game::Combo& C = T.combos()[i];
			const game::Trainer::MoveProgress& P = T.progress(i);
			DrawText(*MovePhysKo::Text(C.name), MoveColor(C.move), X + 36, RowY, Big, NameScale);
			DrawText(MovePhysKo::Keys(game::comboText(C)), FLinearColor::White, X + 36, RowY + RowH * 0.48f, Small, 1.1f);
			const FString Status = FString::Printf(TEXT("순서 성공 %d"), P.commandOk);
			DrawText(Status, Dim, X + W * 0.6f, RowY + 4, Small, 1.1f);
			if (P.practiced)
			{
				DrawText(TEXT("연습 완료"), Good, X + W - 120, RowY + 4, Small, 1.2f);
			}
		}
		else
		{
			DrawText(TEXT("맵 테스트"), FLinearColor(0.4f, 0.8f, 1.0f), X + 36, RowY, Big, NameScale);
			DrawText(FString::Printf(TEXT("캐릭터로 맵에서 직접 - 연습한 무빙의 커맨드만 표시 (%d개 연습함)"),
			                         T.practicedCount()),
			         FLinearColor::White, X + 36, RowY + RowH * 0.48f, Small, 1.1f);
		}
		RowY += RowH;
	}
	DrawText(TEXT("위/아래 (W/S): 선택     Enter: 시작     커맨드 화면에서: Enter = 맵 테스트, Backspace = 이 목록으로"), Dim, X,
	         Canvas->ClipY - 44, Small, 1.25f);
}

void AMovePhysHUD::DrawKeyStrip(const AMovePhysCharacter& Pawn, float CenterX, float Y)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	struct FStripKey
	{
		const TCHAR* Label;
		float W;
		bool bDown;
	};
	const FStripKey Keys[] = {
		{TEXT("W"), 50, PC->IsInputKeyDown(EKeys::W)},
		{TEXT("A"), 50, PC->IsInputKeyDown(EKeys::A)},
		{TEXT("S"), 50, PC->IsInputKeyDown(EKeys::S)},
		{TEXT("D"), 50, PC->IsInputKeyDown(EKeys::D)},
		{TEXT("Shift"), 72, PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift)},
		{TEXT("Ctrl"), 66, PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl)},
		{TEXT("Space"), 120, PC->IsInputKeyDown(EKeys::SpaceBar)},
		{TEXT("Wheel dn"), 100, Pawn.IsWheelDownLit()},
		{TEXT("Wheel up"), 100, Pawn.IsWheelUpLit()},
		{TEXT("Mouse L"), 90, Pawn.GetMouseDirection() < 0},
		{TEXT("Mouse R"), 90, Pawn.GetMouseDirection() > 0},
	};
	constexpr float Gap = 6.0f;
	float Total = 0.0f;
	for (const FStripKey& K : Keys)
	{
		Total += K.W + Gap;
	}
	float X = CenterX - Total * 0.5f;
	for (const FStripKey& K : Keys)
	{
		DrawKey(X, Y, K.W, 50, K.Label, K.bDown);
		X += K.W + Gap;
	}
}

void AMovePhysHUD::DrawInputGroups(const std::vector<game::InputGroup>& Groups, float X, float Y, float MaxX, double Now)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	constexpr size_t MaxShown = 10;
	const size_t First = Groups.size() > MaxShown ? Groups.size() - MaxShown : 0;
	const float StartX = X;
	float Cx = X;
	float Cy = Y;
	for (size_t i = First; i < Groups.size(); ++i)
	{
		const game::InputGroup& G = Groups[i];
		float Alpha = 1.0f;
		if (Now >= 0.0)
		{
			Alpha = static_cast<float>(FMath::Clamp(1.0 - (Now - G.time - 3.0) / 3.0, 0.3, 1.0));
		}
		const FString Text = MovePhysKo::Keys(G.text);
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(Text, Tw, Th, Big, 1.1f);
		const FString GapText = i > First ? FString::Printf(TEXT("+%.2f초"), G.gap) : FString();
		const float ArrowW = i > First ? 70.0f : 0.0f;
		if (Cx + ArrowW + Tw + 20 > MaxX && Cx > StartX)
		{
			Cx = StartX;
			Cy += 58.0f;
		}
		if (i > First)
		{
			DrawText(GapText, FLinearColor(0.6f, 0.85f, 1.0f, Alpha), Cx + 6, Cy - 2, Small, 1.05f);
			DrawText(TEXT(">"), FLinearColor(1, 1, 1, Alpha), Cx + 26, Cy + 14, Big, 1.1f);
			Cx += ArrowW;
		}
		DrawRect(FLinearColor(0.12f, 0.14f, 0.2f, Alpha), Cx, Cy + 8, Tw + 20, 34);
		DrawText(Text, FLinearColor(1, 1, 1, Alpha), Cx + 10, Cy + 12, Big, 1.1f);
		Cx += Tw + 28;
	}
	if (Groups.empty())
	{
		DrawText(TEXT("(아직 없음)"), Dim, X, Y + 12, Small, 1.2f);
	}
}

void AMovePhysHUD::DrawTrainerCommand(const AMovePhysCharacter& Pawn, const game::Trainer& T)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const game::Combo& C = T.current();
	const game::CommandCheck& Cmd = T.command();
	using EState = game::CommandCheck::State;
	const float X = 80.0f;
	const float Y = 40.0f;

	DrawText(TEXT("1 / 2 단계   커맨드"), Dim, X, Y, Small, 1.4f);
	DrawText(*MovePhysKo::Text(C.name), MoveColor(C.move), X, Y + 24, Big, 2.0f);
	DrawText(FString::Printf(TEXT("이 순서대로 키를 누르세요. 아래 타이밍은 맵에서 맞출 기준이에요 (ms = 실제 시간, t = %.0f Hz 물리 틱)."), Pawn.GetMovePhys()->GetTickRate()), FLinearColor::White, X, Y + 80, Small, 1.3f);

	// 커맨드 칸
	const float BoxY = Y + 120.0f;
	const float BoxH = 70.0f;
	float Bx = X;
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		const FString Label = MovePhysKo::Keys(game::stepText(C.steps[i]));
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(Label, Tw, Th, Big, 1.4f);
		const float Bw = FMath::Max(130.0f, Tw + 40.0f);
		const bool bDone = Cmd.stepDone(i);
		const bool bFailed = Cmd.state() == EState::Fail && i == Cmd.currentStep();
		const bool bCurrent = Cmd.state() == EState::Running && i == Cmd.currentStep();
		const FLinearColor Fill = bDone ? FLinearColor(0.12f, 0.45f, 0.22f) : bFailed ? FLinearColor(0.55f, 0.13f, 0.13f) : FLinearColor(0.1f, 0.11f, 0.16f);
		DrawRect(Fill, Bx, BoxY, Bw, BoxH);
		if (bCurrent)
		{
			const FLinearColor E = Highlight;
			DrawLine(Bx, BoxY, Bx + Bw, BoxY, E, 3.0f);
			DrawLine(Bx, BoxY + BoxH, Bx + Bw, BoxY + BoxH, E, 3.0f);
			DrawLine(Bx, BoxY, Bx, BoxY + BoxH, E, 3.0f);
			DrawLine(Bx + Bw, BoxY, Bx + Bw, BoxY + BoxH, E, 3.0f);
		}
		DrawText(FString::Printf(TEXT("%d"), static_cast<int32>(i + 1)), Dim, Bx + 6, BoxY + 4, Small, 1.0f);
		DrawCenteredText(Label, FLinearColor::White, Bx + Bw * 0.5f, BoxY + BoxH * 0.5f - 16.0f, Big, 1.4f);
		Bx += Bw;
		if (i + 1 < C.steps.size())
		{
			DrawCenteredText(TEXT(">"), Dim, Bx + 22, BoxY + BoxH * 0.5f - 16.0f, Big, 1.4f);
			Bx += 44.0f;
		}
	}

	// 칸별 설명 (왼쪽) + 타이밍 (오른쪽: 앞 칸과의 간격, 허용 범위)
	const double TickRate = Pawn.GetMovePhys()->GetTickRate();
	const float TimingX = FMath::Max(X + 560.0f, Canvas->ClipX * 0.55f);
	float Hy = BoxY + BoxH + 16.0f;
	DrawText(TEXT("타이밍"), Dim, TimingX, Hy - 2, Small, 1.1f);
	Hy += 20.0f;
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		const game::ComboStep& S = C.steps[i];
		DrawText(FString::Printf(TEXT("%d.  %s   -   %s"), static_cast<int32>(i + 1), *MovePhysKo::Keys(game::stepText(S)),
		                         *MovePhysKo::Text(S.hint)),
		         FLinearColor(0.85f, 0.85f, 0.85f), X, Hy, Small, 1.25f);
		const double Gap = i > 0 ? S.time - C.steps[i - 1].time : 0.0;
		const FString GapText = i > 0 ? FString::Printf(TEXT("+%.0f ms (%d t)"), Gap * 1000.0, Ticks(Gap, TickRate)) : FString(TEXT("시작"));
		DrawText(FString::Printf(TEXT("%-16s  허용 -%.0f .. +%.0f ms%s"), *GapText, S.early * 1000.0, S.late * 1000.0,
		                         S.earlyFails ? TEXT("   빠르면 실패") : TEXT("")),
		         FLinearColor(0.6f, 0.85f, 1.0f), TimingX, Hy, Small, 1.2f);
		Hy += 22.0f;
	}
	DrawText(MovePhysKo::Text(C.tip), FLinearColor(0.85f, 0.85f, 0.55f), X, Hy + 4, Small, 1.15f);

	// 결과
	const float Ry = Hy + 46.0f;
	switch (Cmd.state())
	{
	case EState::Waiting:
		DrawText(TEXT("첫 키를 누르면 시작"), Dim, X, Ry, Big, 1.3f);
		break;
	case EState::Running:
		DrawText(FString::Printf(TEXT("%d / %d 칸"), static_cast<int32>(Cmd.currentStep() + 1), static_cast<int32>(C.steps.size())),
		         FLinearColor::White, X, Ry, Big, 1.3f);
		break;
	case EState::Success:
		DrawText(TEXT("순서 정답!"), Good, X, Ry, Big, 2.0f);
		break;
	case EState::Fail:
		DrawText(TEXT("틀림"), Bad, X, Ry, Big, 2.0f);
		DrawText(MovePhysKo::FailReason(Cmd.failReason()), Bad, X + 170, Ry + 14, Small, 1.4f);
		break;
	}

	// 실제로 누른 키
	const float Iy = Ry + 70.0f;
	DrawText(TEXT("내 입력   (0.08초 안에 누른 키는 + 로 묶음, 간격 = 앞 키와의 시간)"), Dim, X, Iy, Small, 1.2f);
	DrawInputGroups(game::groupInputs(Cmd.attemptKeys(), game::releaseKeysOf(C, true)), X, Iy + 26, Canvas->ClipX - 80.0f, -1.0);

	// 성공 횟수 / 다음 단계
	const float Cy = Iy + 150.0f;
	const int32 Ok = Cmd.successCount();
	const bool bReady = Ok >= game::Trainer::kCommandGoal;
	DrawText(FString::Printf(TEXT("성공  %d / %d"), Ok, game::Trainer::kCommandGoal), bReady ? Good : FLinearColor::White, X, Cy, Big, 1.3f);
	DrawText(bReady ? TEXT("Enter: 2단계 맵 테스트  (준비 완료!)") : TEXT("Enter: 2단계 맵 테스트로 건너뛰기"), bReady ? Good : Dim, X + 260, Cy + 6,
	         Small, 1.4f);

	DrawKeyStrip(Pawn, Canvas->ClipX * 0.5f, Canvas->ClipY - 120.0f);
	DrawText(TEXT("Enter: 2단계 맵 테스트     Backspace: 목록으로"), Dim, X, Canvas->ClipY - 44, Small, 1.25f);
}

int32 AMovePhysHUD::DrawWrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxW, UFont* Font, float Scale)
{
	const TArray<FString> Lines = WrapLines(Text, MaxW, Font, Scale);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		DrawText(Lines[i], Color, X, Y + 24.0f * static_cast<float>(i), Font, Scale);
	}
	return FMath::Max(Lines.Num(), 1);
}
// ===========================================================================
// 맵 테스트: 연습한 기술의 커맨드 + 실제로 누른 키
// ===========================================================================

void AMovePhysHUD::DrawCommandBar(const AMovePhysCharacter& Pawn, const UMovePhysMovementComponent& Movement)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const game::Combo* C = Pawn.GetCurrentCombo();
	const game::MoveTracker& Tracker = Pawn.GetTracker();

	const FString Name = C ? MovePhysKo::Text(C->name) : FString(TEXT("자유 주행"));
	const FString Command = C ? MovePhysKo::Keys(game::comboText(*C)) : FString(TEXT("레인: 1-6      코스: 7-9"));
	const float NameScale = 1.5f;
	const float CmdScale = 1.3f;
	const float Pad = 22.0f;
	const float LineH = 34.0f;

	// 커맨드 상자: 화면 가운데, 너무 길면 ">" 에서 줄바꿈
	const float MaxBoxW = Canvas->ClipX * 0.5f;
	const TArray<FString> Lines = WrapLines(Command, MaxBoxW - 2.0f * Pad, Big, CmdScale);
	float TextW = 0.0f;
	for (const FString& L : Lines)
	{
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(L, Tw, Th, Big, CmdScale);
		TextW = FMath::Max(TextW, Tw);
	}
	const float BoxW = TextW + 2.0f * Pad;
	const float BoxH = 18.0f + LineH * static_cast<float>(Lines.Num());
	const float BoxX = (Canvas->ClipX - BoxW) * 0.5f;
	const float BoxY = 18.0f;

	// 방금 이 기술 성공 → 상자가 초록으로
	const double SimTime = Movement.GetSimTime();
	const double Last = C ? Tracker.lastTime(C->move) : -1.0;
	const bool bJustDone = C && Last >= 0.0 && SimTime - Last < game::kJudgementTime;
	DrawRect(bJustDone ? FLinearColor(0.12f, 0.5f, 0.22f, 0.85f) : FLinearColor(0.03f, 0.04f, 0.06f, 0.7f), BoxX, BoxY, BoxW, BoxH);
	const FLinearColor Border = bJustDone ? Good : FLinearColor(0.92f, 0.92f, 0.92f, 0.95f);
	DrawRect(Border, BoxX, BoxY, BoxW, 2.0f);
	DrawRect(Border, BoxX, BoxY + BoxH - 2.0f, BoxW, 2.0f);
	DrawRect(Border, BoxX, BoxY, 2.0f, BoxH);
	DrawRect(Border, BoxX + BoxW - 2.0f, BoxY, 2.0f, BoxH);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		DrawText(Lines[i], C ? FLinearColor::White : Dim, BoxX + Pad, BoxY + 9.0f + LineH * static_cast<float>(i), Big, CmdScale);
	}

	// 기술 이름: 상자 왼쪽. 자리가 없으면(왼쪽 위 속도 표시와 겹침) 상자 위 가운데
	float Nw = 0.0f;
	float Nh = 0.0f;
	GetTextSize(Name, Nw, Nh, Big, NameScale);
	const FLinearColor NameColor = C ? MoveColor(C->move) : Dim;
	if (BoxX - 30.0f - Nw > 380.0f)
	{
		DrawText(Name, NameColor, BoxX - 30.0f - Nw, BoxY + (BoxH - Nh) * 0.5f, Big, NameScale);
	}
	else
	{
		DrawRect(FLinearColor(0.03f, 0.04f, 0.06f, 0.7f), BoxX, BoxY + BoxH, Nw + 16.0f, Nh + 4.0f);
		DrawText(Name, NameColor, BoxX + 8.0f, BoxY + BoxH + 2.0f, Big, NameScale * 0.8f);
	}
	if (C)
	{
		const int32 Count = Tracker.count(C->move);
		DrawText(FString::Printf(TEXT("x%d"), Count), Count > 0 ? Good : Dim, BoxX + BoxW + 16.0f, BoxY + (BoxH - 26.0f) * 0.5f, Big, 1.2f);
	}

	// 그 아래: 실제로 누른 키 (묶음 + 간격)
	const std::array<bool, game::kKeyCount> ReleaseKeys = C ? game::releaseKeysOf(*C) : std::array<bool, game::kKeyCount>{};
	const float KeysY = BoxY + BoxH + 34.0f;
	const float KeysX = Canvas->ClipX * 0.24f;
	DrawInputGroups(game::groupInputs(Pawn.GetKeyEvents(), ReleaseKeys), KeysX, KeysY, Canvas->ClipX * 0.76f, Pawn.GetRealTime());
	(void)Small;
}

TArray<FString> AMovePhysHUD::WrapLines(const FString& Text, float MaxW, UFont* Font, float Scale)
{
	TArray<FString> Parts;
	Text.ParseIntoArray(Parts, TEXT(">"), true);
	TArray<FString> Out;
	FString Line;
	for (const FString& Raw : Parts)
	{
		const FString Part = Raw.TrimStartAndEnd();
		const FString Candidate = Line.IsEmpty() ? Part : Line + TEXT("  >  ") + Part;
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(Candidate, Tw, Th, Font, Scale);
		if (Tw > MaxW && !Line.IsEmpty())
		{
			Out.Add(Line + TEXT("  >"));
			Line = Part;
		}
		else
		{
			Line = Candidate;
		}
	}
	if (!Line.IsEmpty() || Out.Num() == 0)
	{
		Out.Add(Line);
	}
	return Out;
}
void AMovePhysHUD::DrawPracticedPanel(const AMovePhysCharacter& Pawn, const UMovePhysMovementComponent& Movement)
{
	UFont* Small = GEngine->GetSmallFont();
	const game::Trainer& T = Pawn.GetTrainer();
	const game::MoveTracker& Tracker = Pawn.GetTracker();
	std::vector<size_t> Shown;
	std::array<bool, game::kKeyCount> ReleaseKeys{};
	for (size_t i = 0; i < T.combos().size(); ++i)
	{
		if (!T.progress(i).practiced) continue;
		Shown.push_back(i);
		const std::array<bool, game::kKeyCount> R = game::releaseKeysOf(T.combos()[i]);
		for (size_t k = 0; k < R.size(); ++k) ReleaseKeys[k] = ReleaseKeys[k] || R[k];
	}

	const float W = 760.0f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = 16.0f;
	const float RowsH = static_cast<float>(FMath::Max<size_t>(Shown.size(), 1)) * 28.0f;
	const float H = 40.0f + RowsH + 120.0f;
	DrawRect(FLinearColor(0.05f, 0.06f, 0.08f, 0.8f), X, Y, W, H);
	DrawText(TEXT("2 / 2 단계   맵 테스트  -  연습한 무빙"), Dim, X + 16, Y + 10, Small, 1.2f);
	DrawText(TEXT("Backspace: 트레이너"), Dim, X + W - 150, Y + 10, Small, 1.1f);

	const double SimTime = Movement.GetSimTime();
	float Ry = Y + 38.0f;
	if (Shown.empty())
	{
		DrawText(TEXT("아직 연습한 무빙이 없어요 - 트레이너에서 커맨드를 한 번 맞추세요"), Warn, X + 16, Ry, Small, 1.25f);
	}
	for (size_t i : Shown)
	{
		const game::Combo& C = T.combos()[i];
		const double Last = Tracker.lastTime(C.move);
		if (Last >= 0.0 && SimTime - Last < game::kJudgementTime)
		{
			DrawRect(FLinearColor(0.15f, 0.55f, 0.25f, 0.6f), X + 6, Ry - 3, W - 12, 26);  // 방금 성공
		}
		DrawText(*MovePhysKo::Text(C.name), MoveColor(C.move), X + 16, Ry, Small, 1.35f);
		DrawText(MovePhysKo::Keys(game::comboText(C)), FLinearColor::White, X + 190, Ry, Small, 1.35f);
		const int32 Count = Tracker.count(C.move);
		DrawText(FString::Printf(TEXT("x%d"), Count), Count > 0 ? Good : Dim, X + W - 60, Ry, Small, 1.35f);
		Ry += 28.0f;
	}

	const float Ky = Y + 40.0f + RowsH + 6.0f;
	DrawText(TEXT("내 입력"), Dim, X + 16, Ky, Small, 1.1f);
	DrawInputGroups(game::groupInputs(Pawn.GetKeyEvents(), ReleaseKeys), X + 16, Ky + 18, X + W - 16, Pawn.GetRealTime());
}