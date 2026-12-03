#include "MovePhysHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "MovePhysCharacter.h"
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
		case game::Move::ZipEntry: return FLinearColor(0.43f, 0.67f, 1.0f);
		case game::Move::ZipSuperJump: return FLinearColor(1.0f, 0.94f, 0.47f);
		case game::Move::ZipCrouch: return FLinearColor(0.67f, 0.78f, 1.0f);
		default: return FLinearColor(0.8f, 0.8f, 0.8f);
		}
	}

	const game::MoveGuide& GuideFor(game::Move M) { return game::moveGuides()[game::index(M)]; }
}

namespace
{
	const TCHAR* StateText(const movephys::Player& P)
	{
		if (P.onZipline()) return P.zipVertical ? TEXT("ZIPLINE (vertical)") : TEXT("ZIPLINE");
		if (P.sliding) return TEXT("SLIDE");
		if (!P.onGround) return P.crouched ? TEXT("AIR (crouch)") : TEXT("AIR");
		return P.crouched ? TEXT("CROUCH") : TEXT("GROUND");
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

	const AMovePhysCharacter* Pawn = Cast<AMovePhysCharacter>(GetOwningPawn());
	if (!Pawn || !Canvas || !Pawn->GetMovePhys())
	{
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

	const double Speed = P->speed2D();
	DrawText(FString::Printf(TEXT("%.0f u/s"), Speed), FLinearColor::White, 24, 20, Big, 2.0f);
	DrawText(FString::Printf(TEXT("%.1f km/h    peak %.0f u/s"), Speed * 0.0254 * 3.6, Movement.GetPeakSpeed()),
	         FLinearColor(0.8f, 0.8f, 0.8f), 24, 74, Small, 1.4f);
	DrawText(StateText(*P), StateColor(*P), 24, 100, Big, 1.3f);
	if (P->sprinting)
	{
		DrawText(TEXT("SPRINT"), FLinearColor::Green, 220, 104, Big, 1.0f);
	}
	if (Movement.GetWallJumpFlash() > 0.0)
	{
		DrawText(TEXT("WALL JUMP"), FLinearColor(1.0f, 0.4f, 0.8f), 320, 104, Big, 1.0f);
	}

	// 슬라이드 부스트
	const float BarW = 220.0f;
	if (P->slideBoostTimer <= 0.0)
	{
		DrawRect(FLinearColor::Green, 24, 140, BarW, 8);
		DrawText(TEXT("slide boost ready"), FLinearColor::Green, 24, 152, Small, 1.2f);
	}
	else
	{
		const float Ready = static_cast<float>(1.0 - P->slideBoostTimer / Cfg.slideBoostCooldown);
		DrawRect(FLinearColor(0.25f, 0.25f, 0.25f), 24, 140, BarW, 8);
		DrawRect(FLinearColor(1.0f, 0.6f, 0.1f), 24, 140, BarW * Ready, 8);
		DrawText(FString::Printf(TEXT("slide boost %.1fs"), P->slideBoostTimer), FLinearColor(1.0f, 0.6f, 0.1f), 24, 152, Small, 1.2f);
	}
	DrawText(FString::Printf(TEXT("pos %.0f %.0f %.0f u   area: %s"), P->pos.x, P->pos.y, P->pos.z, *Pawn->GetAreaName()),
	         FLinearColor(0.6f, 0.6f, 0.6f), 24, 176, Small, 1.2f);

	// 오른쪽 위: 물리 틱, 상태 표시
	const float Rx = Canvas->ClipX - 300.0f;
	DrawText(FString::Printf(TEXT("%.0f Hz physics (F2)"), Movement.GetTickRate()), FLinearColor(0.6f, 0.6f, 0.6f), Rx, 20, Small, 1.3f);
	float FlagY = 44.0f;
	if (Movement.bPaused)
	{
		DrawText(TEXT("PAUSED"), FLinearColor::Red, Rx, FlagY, Small, 1.5f);
		FlagY += 26.0f;
	}
	if (Movement.TimeScale != 1.0f)
	{
		DrawText(TEXT("SLOW x0.25"), FLinearColor(1.0f, 0.6f, 0.1f), Rx, FlagY, Small, 1.5f);
		FlagY += 26.0f;
	}
	if (Pawn->IsThirdPerson())
	{
		DrawText(TEXT("3RD PERSON"), FLinearColor(0.4f, 0.75f, 1.0f), Rx, FlagY, Small, 1.5f);
	}

	// 조준점
	if (!Pawn->IsThirdPerson())
	{
		DrawRect(FLinearColor::White, Canvas->ClipX * 0.5f - 2.0f, Canvas->ClipY * 0.5f - 2.0f, 4.0f, 4.0f);
	}
	// 집라인을 잡을 수 있는 위치면 안내
	if (Movement.CanGrabZipline())
	{
		DrawCenteredText(TEXT("[E] GRAB ZIPLINE"), FLinearColor::Yellow, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f + 40.0f, Big, 1.2f);
	}

	DrawSpeedGraph(Movement, 24.0f, Canvas->ClipY - 150.0f, 420.0f, 126.0f);
	DrawHelp(34.0f, 210.0f);  // 왼쪽 (오른쪽 아래는 입력 창)
	DrawGuidePanel(*Pawn);
	DrawJudgement(*Pawn, Movement);
	DrawInputWindow(*Pawn);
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
	DrawText(TEXT("INPUT"), FLinearColor(0.6f, 0.6f, 0.6f), X0 + 12, Y0 + 8, Small, 1.2f);

	const float X = X0 + 12.0f;
	const float Y = Y0 + 32.0f;
	const float WheelX = X + 3 * (K + G);
	DrawKey(X + (K + G), Y, K, K, TEXT("W"), PC->IsInputKeyDown(EKeys::W));
	const bool bZip = P && P->onZipline();
	DrawKey(X + 2 * (K + G), Y, K, K, TEXT("E"), PC->IsInputKeyDown(EKeys::E), bZip ? TEXT("ZIP") : TEXT("use"),
	        bZip ? FLinearColor(0.25f, 0.65f, 0.85f) : FLinearColor(0.2f, 0.6f, 0.3f));
	DrawKey(WheelX, Y, WheelW, K, TEXT("Wheel up"), Pawn.IsWheelUpLit(), TEXT("forward"));
	DrawKey(X, Y + (K + G), K, K, TEXT("A"), PC->IsInputKeyDown(EKeys::A));
	DrawKey(X + (K + G), Y + (K + G), K, K, TEXT("S"), PC->IsInputKeyDown(EKeys::S));
	DrawKey(X + 2 * (K + G), Y + (K + G), K, K, TEXT("D"), PC->IsInputKeyDown(EKeys::D));
	DrawKey(WheelX, Y + (K + G), WheelW, K, TEXT("Wheel dn"), Pawn.IsWheelDownLit(), TEXT("jump"));

	// Shift 는 토글: 켜져 있으면(달리는 중) 초록, 손으로 누르는 순간은 노란 테두리
	const float Row3 = Y + 2 * (K + G);
	DrawKey(X, Row3, 72, K, TEXT("Shift"), bSprinting, bSprinting ? TEXT("SPRINT ON") : TEXT("sprint off"));
	if (PC->IsInputKeyDown(EKeys::LeftShift))
	{
		DrawLine(X, Row3 - 2, X + 72, Row3 - 2, FLinearColor::Yellow, 3.0f);
	}
	DrawKey(X + 72 + G, Row3, 66, K, TEXT("Ctrl"), PC->IsInputKeyDown(EKeys::LeftControl), bSliding ? TEXT("SLIDE") : TEXT("crouch"),
	        bSliding ? FLinearColor(0.85f, 0.5f, 0.15f) : FLinearColor(0.2f, 0.6f, 0.3f));
	const float SpaceX = X + 72 + 66 + 2 * G;
	DrawKey(SpaceX, Row3, WheelX + WheelW - SpaceX, K, TEXT("Space"), PC->IsInputKeyDown(EKeys::SpaceBar), TEXT("jump"));

	// 마우스 좌우 회전 막대 (에어 스트레이프 때 A/D 와 같은 방향인지 확인)
	const float BarY = Row3 + K + 12.0f;
	const float BarW = WheelX + WheelW - X;
	const float Cx = X + BarW * 0.5f;
	DrawRect(FLinearColor(0.08f, 0.09f, 0.11f, 0.85f), X, BarY, BarW, 10);
	const float Turn = FMath::Clamp(static_cast<float>(Pawn.GetMouseTurn()) * 4.0f, -BarW * 0.5f, BarW * 0.5f);
	DrawRect(FLinearColor(0.4f, 0.75f, 1.0f), Turn < 0 ? Cx + Turn : Cx, BarY, FMath::Abs(Turn), 10);
	DrawLine(Cx, BarY - 2, Cx, BarY + 12, FLinearColor::White);
	DrawText(TEXT("mouse L"), FLinearColor(0.5f, 0.5f, 0.5f), X, BarY + 12, Small, 0.95f);
	DrawText(TEXT("mouse R"), FLinearColor(0.5f, 0.5f, 0.5f), X + BarW - 48, BarY + 12, Small, 0.95f);

	// 최근 입력 순서: 위가 최신. 오른쪽 숫자 = 바로 앞 입력과의 간격(초)
	const float Hy = BarY + 36.0f;
	DrawText(TEXT("RECENT INPUT  (gap from previous)"), FLinearColor(0.6f, 0.6f, 0.6f), X, Hy, Small, 1.05f);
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
			DrawText(FString::Printf(TEXT("+%.2fs"), Gap), FLinearColor(0.6f, 0.85f, 1.0f, Alpha), X + 120, Ry, Small, 1.15f);
		}
		DrawText(FString::Printf(TEXT("%.1fs ago"), Age), FLinearColor(0.5f, 0.5f, 0.5f, Alpha), X + 200, Ry, Small, 1.0f);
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

	DrawText(FString::Printf(TEXT("GUIDE %d/%d"), GuideIndex + 1, static_cast<int32>(Map.guides.size())),
	         FLinearColor(0.6f, 0.6f, 0.6f), X + 18, Y + 10, Small, 1.2f);
	DrawText(ToFString(Area.name), MoveColor(Area.target), X + 18, Y + 28, Big, 1.4f);
	const int32 Success = Pawn.GetTracker().count(Area.target);
	DrawText(FString::Printf(TEXT("success %d"), Success), Success > 0 ? FLinearColor::Green : FLinearColor(0.6f, 0.6f, 0.6f),
	         X + W - 130, Y + 34, Small, 1.4f);

	float Sy = Y + 70.0f;
	int32 Step = 1;
	for (const char* S : Guide.steps)
	{
		if (!S || !*S) continue;
		DrawText(FString::Printf(TEXT("%d.  %s"), Step++, UTF8_TO_TCHAR(S)), FLinearColor::White, X + 22, Sy, Small, 1.3f);
		Sy += 22.0f;
	}
	DrawText(UTF8_TO_TCHAR(Guide.tip), FLinearColor(0.85f, 0.85f, 0.55f), X + 22, Sy + 4, Small, 1.1f);

	// 바닥 색 띠 범례
	const float Ly = Sy + 24.0f;
	struct FLegend { game::Rgba Color; const TCHAR* Text; };
	const FLegend Legend[] = {{game::strip::kSprint, TEXT("sprint")}, {game::strip::kCrouch, TEXT("crouch")},
	                          {game::strip::kJump, TEXT("jump")}, {game::strip::kWall, TEXT("wall")}, {game::strip::kGoal, TEXT("goal")}};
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
	DrawCenteredText(ToFString(J.event->text), Color, Cx, Y, Big, 2.0f);

	if (J.onGuide)
	{
		if (J.isTarget)
		{
			DrawCenteredText(TEXT("GOOD!  this map's move"), FLinearColor(0.3f, 1.0f, 0.4f, Alpha), Cx, Y + 44.0f, Big, 1.4f);
		}
		else
		{
			const FString Msg = FString::Printf(TEXT("NOT THIS MAP'S MOVE  -  target: %s"), UTF8_TO_TCHAR(GuideFor(J.target).name));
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

	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	const float W = 560.0f;
	const float H = 330.0f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = (Canvas->ClipY - H) * 0.5f;
	DrawRect(FLinearColor(0.09f, 0.1f, 0.13f, 0.97f), X, Y, W, H);
	DrawText(TEXT("MENU  (F8)"), FLinearColor::White, X + 24, Y + 18, Big, 1.6f);

	const int32 Selection = Pawn.GetMenuSelection();
	auto Row = [&](int32 Item, float RowY, const FString& Label, const FString& Value, const FString& Sub)
	{
		const bool bSel = Selection == Item;
		if (bSel)
		{
			DrawRect(FLinearColor(0.2f, 0.22f, 0.3f, 1.0f), X + 16, RowY - 6, W - 32, 62);
			DrawText(TEXT(">"), Sel, X + 22, RowY + 4, Big, 1.3f);
		}
		DrawText(Label, bSel ? FLinearColor::White : Dim, X + 46, RowY, Small, 1.4f);
		if (!Value.IsEmpty())
		{
			DrawText(FString::Printf(TEXT("<  %s  >"), *Value), bSel ? Sel : FLinearColor::White, X + 330, RowY + 2, Big, 1.3f);
		}
		if (!Sub.IsEmpty())
		{
			DrawText(Sub, Dim, X + 46, RowY + 26, Small, 1.1f);
		}
	};

	const float Sens = Pawn.Sensitivity;
	Row(AMovePhysCharacter::MenuSensitivity, Y + 80, TEXT("Mouse sensitivity (Apex scale)"), FString::Printf(TEXT("%.2f"), Sens),
	    FString::Printf(TEXT("%.4f deg / count   (Shift = x10)"), AMovePhysCharacter::DegPerCount * Sens));
	Row(AMovePhysCharacter::MenuTickRate, Y + 152, TEXT("Physics tick rate"), FString::Printf(TEXT("%.0f Hz"), Movement.GetTickRate()),
	    TEXT("60 / 120 / 144 / 200 / 240"));
	Row(AMovePhysCharacter::MenuResume, Y + 224, TEXT("Resume"), FString(), TEXT("Enter / Space"));

	DrawText(TEXT("Up/Down: select    Left/Right or Wheel: change    F8: close"), Dim, X + 24, Y + H - 30, Small, 1.1f);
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
	DrawText(TEXT("speed (last 5s)"), FLinearColor(0.8f, 0.8f, 0.8f), X + 6, Y + 4, GEngine->GetSmallFont(), 1.1f);
}

void AMovePhysHUD::DrawHelp(float X, float Y)
{
	static const TCHAR* Lines[] = {
		TEXT("WASD / Wheel up   move (wheel = 1 tick forward)"),
		TEXT("Mouse             look"),
		TEXT("Shift             sprint toggle"),
		TEXT("Space / Wheel dn  jump (wheel = bhop)"),
		TEXT("Ctrl              crouch / slide"),
		TEXT("E                 grab zipline (Space jump off, Ctrl drop)"),
		TEXT("1-9, 0            guide maps 1-10 (one move each)"),
		TEXT("[ / ]             prev/next (guide 11, test areas)"),
		TEXT("R  respawn   V  3rd person"),
		TEXT("T  slow x0.25   P  pause"),
		TEXT("F2 physics tick rate"),
		TEXT("F8 menu (mouse sensitivity)"),
		TEXT("Esc (editor)  stop play"),
	};
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), X - 10, Y - 8, 400, UE_ARRAY_COUNT(Lines) * 18.0f + 16);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		DrawText(Lines[i], FLinearColor(0.92f, 0.92f, 0.92f), X, Y + i * 18.0f, GEngine->GetSmallFont(), 1.0f);
	}
}
