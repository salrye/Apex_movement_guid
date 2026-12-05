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
	if (Pawn->IsTrainerMode())
	{
		DrawTrainer(*Pawn);  // 캐릭터 없이 글자만
		DrawTopLeftMenu(*Pawn);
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
	DrawText(FString::Printf(TEXT("%.1f km/h    peak %.0f u/s"), Speed * 0.0254 * 3.6, Movement.GetPeakSpeed()),
	         FLinearColor(0.8f, 0.8f, 0.8f), 24, Top + 54, Small, 1.4f);
	DrawText(StateText(*P), StateColor(*P), 24, Top + 80, Big, 1.3f);
	if (P->sprinting)
	{
		DrawText(TEXT("SPRINT"), FLinearColor::Green, 220, Top + 84, Big, 1.0f);
	}
	if (Movement.GetWallJumpFlash() > 0.0)
	{
		DrawText(TEXT("WALL JUMP"), FLinearColor(1.0f, 0.4f, 0.8f), 320, Top + 84, Big, 1.0f);
	}

	// 슬라이드 부스트
	const float BarW = 220.0f;
	if (P->slideBoostTimer <= 0.0)
	{
		DrawRect(FLinearColor::Green, 24, Top + 120, BarW, 8);
		DrawText(TEXT("slide boost ready"), FLinearColor::Green, 24, Top + 132, Small, 1.2f);
	}
	else
	{
		const float Ready = static_cast<float>(1.0 - P->slideBoostTimer / Cfg.slideBoostCooldown);
		DrawRect(FLinearColor(0.25f, 0.25f, 0.25f), 24, Top + 120, BarW, 8);
		DrawRect(FLinearColor(1.0f, 0.6f, 0.1f), 24, Top + 120, BarW * Ready, 8);
		DrawText(FString::Printf(TEXT("slide boost %.1fs"), P->slideBoostTimer), FLinearColor(1.0f, 0.6f, 0.1f), 24, Top + 132, Small, 1.2f);
	}
	DrawText(FString::Printf(TEXT("pos %.0f %.0f %.0f u   area: %s"), P->pos.x, P->pos.y, P->pos.z, *Pawn->GetAreaName()),
	         FLinearColor(0.6f, 0.6f, 0.6f), 24, Top + 156, Small, 1.2f);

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

	// 바닥 색 띠 범례 (형태만 보기에서는 색 띠가 없으므로 숨김)
	if (AMovePhysTestMap::bShapesOnly)
	{
		return;
	}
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

void AMovePhysHUD::DrawTopLeftMenu(const AMovePhysCharacter& Pawn)
{
	UFont* Small = GEngine->GetSmallFont();
	const bool bOpen = Pawn.IsHelpOpen();
	DrawRect(bOpen ? FLinearColor(0.25f, 0.3f, 0.45f, 0.95f) : FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), 12, 8, 150, 28);
	DrawText(bOpen ? TEXT("F3  MENU  (close)") : TEXT("F3  MENU"), FLinearColor::White, 22, 13, Small, 1.2f);
	if (!bOpen)
	{
		return;
	}
	static const TCHAR* TrainerLines[] = {
		TEXT("TRAINER"),
		TEXT("Up / Down (W / S)   select in the list"),
		TEXT("Enter               next step (command > rhythm > map test)"),
		TEXT("Backspace           back to the list"),
		TEXT(""),
		TEXT("Command keys        W A S D, Shift, Ctrl, Space"),
		TEXT("                    Wheel up = forward tap, Wheel dn = jump"),
		TEXT("                    Mouse L / R = turning the mouse left / right"),
		TEXT("F3                  close this menu"),
	};
	static const TCHAR* MapLines[] = {
		TEXT("MAP TEST"),
		TEXT("WASD / Wheel up     move (wheel = 1 tick forward)"),
		TEXT("Mouse               look"),
		TEXT("Shift               sprint toggle (after W)"),
		TEXT("Space / Wheel dn    jump (wheel = bhop)"),
		TEXT("Ctrl                crouch / slide"),
		TEXT("E                   grab zipline (Space jump off, Ctrl drop)"),
		TEXT("1-9, 0              guide maps 1-10"),
		TEXT("[ / ]               prev / next area"),
		TEXT("R                   respawn here"),
		TEXT("V / T / P           3rd person / slow x0.25 / pause"),
		TEXT("F2                  physics tick rate"),
		TEXT("F8                  menu (mouse sensitivity)"),
		TEXT("]  (after guide 11) Courses: Beginner / Intermediate / Advanced"),
		TEXT("Backspace           back to the trainer"),
		TEXT("F3                  close this menu"),
	};
	const bool bTrainer = Pawn.IsTrainerMode();
	const TCHAR* const* Lines = bTrainer ? TrainerLines : MapLines;
	const int32 Count = bTrainer ? UE_ARRAY_COUNT(TrainerLines) : UE_ARRAY_COUNT(MapLines);
	const float LineH = 20.0f;
	DrawRect(FLinearColor(0.05f, 0.06f, 0.09f, 0.95f), 12, 40, 600, Count * LineH + 20);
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
// 트레이너 화면 (1 커맨드 → 2 리듬). 월드는 가리고 글자만 그린다
// ===========================================================================

namespace
{
	const FLinearColor Dim(0.6f, 0.6f, 0.6f);
	const FLinearColor Good(0.3f, 1.0f, 0.4f);
	const FLinearColor Bad(1.0f, 0.35f, 0.3f);
	const FLinearColor Warn(1.0f, 0.65f, 0.2f);
	const FLinearColor Highlight(1.0f, 0.85f, 0.3f);

	FLinearColor GradeColor(game::Grade G)
	{
		switch (G)
		{
		case game::Grade::Perfect: return FLinearColor(0.35f, 1.0f, 0.95f);
		case game::Grade::Good: return Good;
		case game::Grade::Early:
		case game::Grade::Late: return Warn;
		case game::Grade::Miss: return Bad;
		default: return Dim;
		}
	}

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
	case game::Trainer::Screen::Rhythm: DrawTrainerRhythm(Pawn, T); break;
	}
}

void AMovePhysHUD::DrawTrainerMenu(const game::Trainer& T)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const float X = 80.0f;
	const float Y = 50.0f;
	const float W = Canvas->ClipX - 2.0f * X;
	DrawText(TEXT("MOVEMENT TRAINER"), FLinearColor::White, X, Y, Big, 2.2f);
	DrawText(TEXT("1  COMMAND: key order     >     2  RHYTHM: timing (slow motion -> real time)     >     3  MAP TEST: with the character"),
	         Dim, X, Y + 60, Small, 1.35f);

	// 난이도 머리글 (초급 / 중급 / 상급) + 칸. 화면 높이에 맞춰 칸 높이를 줄인다
	const float HeaderH = 30.0f;
	const float ListTop = Y + 100.0f;
	const float Avail = Canvas->ClipY - 70.0f - ListTop - 3.0f * HeaderH;
	const float RowH = FMath::Clamp(Avail / static_cast<float>(FMath::Max<size_t>(T.menuItemCount(), 1)), 34.0f, 60.0f);
	const float NameScale = RowH >= 50.0f ? 1.35f : 1.15f;
	float RowY = ListTop;
	bool bHasTier = false;
	game::Tier LastTier = game::Tier::Beginner;
	for (size_t i = 0; i < T.menuItemCount(); ++i)
	{
		if (i < T.combos().size() && (!bHasTier || T.combos()[i].tier != LastTier))
		{
			bHasTier = true;
			LastTier = T.combos()[i].tier;
			DrawRect(FLinearColor(0.3f, 0.32f, 0.4f, 1.0f), X - 10, RowY + HeaderH * 0.5f + 2, W + 20, 1.5f);
			const FLinearColor TierColor = LastTier == game::Tier::Beginner       ? FLinearColor(0.45f, 0.85f, 0.5f)
			                               : LastTier == game::Tier::Intermediate ? FLinearColor(1.0f, 0.75f, 0.3f)
			                                                                      : FLinearColor(1.0f, 0.4f, 0.4f);
			DrawRect(FLinearColor(0.04f, 0.05f, 0.07f, 1.0f), X - 4, RowY + 2, 150, HeaderH - 6);
			DrawText(UTF8_TO_TCHAR(game::tierName(LastTier)), TierColor, X + 4, RowY + 4, Small, 1.25f);
			RowY += HeaderH;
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
			DrawText(UTF8_TO_TCHAR(C.name), MoveColor(C.move), X + 36, RowY, Big, NameScale);
			DrawText(ToFString(game::comboText(C)), FLinearColor::White, X + 36, RowY + RowH * 0.48f, Small, 1.1f);
			const FString Status = FString::Printf(TEXT("order OK %d     slow %d/%d     real %d/%d     best streak %d"), P.commandOk,
			                                       FMath::Min(P.slowAttempts, game::Trainer::kSlowAttempts), game::Trainer::kSlowAttempts,
			                                       P.rhythmHits, P.rhythmTries, P.bestStreak);
			DrawText(Status, Dim, X + W * 0.6f, RowY + 4, Small, 1.1f);
			if (P.practiced)
			{
				DrawText(TEXT("PRACTICED"), Good, X + W - 120, RowY + 4, Small, 1.2f);
			}
		}
		else
		{
			DrawText(TEXT("MAP TEST"), FLinearColor(0.4f, 0.8f, 1.0f), X + 36, RowY, Big, NameScale);
			DrawText(FString::Printf(TEXT("play on the map with the character - shows commands of practiced moves only (%d practiced)"),
			                         T.practicedCount()),
			         FLinearColor::White, X + 36, RowY + RowH * 0.48f, Small, 1.1f);
		}
		RowY += RowH;
	}
	DrawText(TEXT("Up/Down (W/S): select     Enter: start     in a move: Enter = next step, Backspace = back to this list"), Dim, X,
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
		const FString Text = ToFString(G.text);
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(Text, Tw, Th, Big, 1.1f);
		const FString GapText = i > First ? FString::Printf(TEXT("+%.2fs"), G.gap) : FString();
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
		DrawText(TEXT("(nothing yet)"), Dim, X, Y + 12, Small, 1.2f);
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

	DrawText(TEXT("STEP 1 / 3   COMMAND"), Dim, X, Y, Small, 1.4f);
	DrawText(UTF8_TO_TCHAR(C.name), MoveColor(C.move), X, Y + 24, Big, 2.0f);
	DrawText(TEXT("Press the keys in this order. Timing does not matter yet."), FLinearColor::White, X, Y + 80, Small, 1.3f);

	// 커맨드 칸
	const float BoxY = Y + 120.0f;
	const float BoxH = 70.0f;
	float Bx = X;
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		const FString Label = ToFString(game::stepText(C.steps[i]));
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

	// 칸별 설명
	float Hy = BoxY + BoxH + 16.0f;
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		DrawText(FString::Printf(TEXT("%d.  %s   -   %s"), static_cast<int32>(i + 1), *ToFString(game::stepText(C.steps[i])),
		                         UTF8_TO_TCHAR(C.steps[i].hint)),
		         FLinearColor(0.85f, 0.85f, 0.85f), X, Hy, Small, 1.25f);
		Hy += 22.0f;
	}
	DrawText(UTF8_TO_TCHAR(C.tip), FLinearColor(0.85f, 0.85f, 0.55f), X, Hy + 4, Small, 1.15f);

	// 결과
	const float Ry = Hy + 46.0f;
	switch (Cmd.state())
	{
	case EState::Waiting:
		DrawText(TEXT("Press the first key to start"), Dim, X, Ry, Big, 1.3f);
		break;
	case EState::Running:
		DrawText(FString::Printf(TEXT("step %d / %d"), static_cast<int32>(Cmd.currentStep() + 1), static_cast<int32>(C.steps.size())),
		         FLinearColor::White, X, Ry, Big, 1.3f);
		break;
	case EState::Success:
		DrawText(TEXT("CORRECT ORDER!"), Good, X, Ry, Big, 2.0f);
		break;
	case EState::Fail:
		DrawText(TEXT("WRONG"), Bad, X, Ry, Big, 2.0f);
		DrawText(ToFString(Cmd.failReason()), Bad, X + 170, Ry + 14, Small, 1.4f);
		break;
	}

	// 실제로 누른 키
	const float Iy = Ry + 70.0f;
	DrawText(TEXT("YOUR INPUT   (keys pressed within 0.08s are joined with +, gap = time from the previous keys)"), Dim, X, Iy, Small, 1.2f);
	DrawInputGroups(game::groupInputs(Cmd.attemptKeys(), game::releaseKeysOf(C, true)), X, Iy + 26, Canvas->ClipX - 80.0f, -1.0);

	// 성공 횟수 / 다음 단계
	const float Cy = Iy + 150.0f;
	const int32 Ok = Cmd.successCount();
	const bool bReady = Ok >= game::Trainer::kCommandGoal;
	DrawText(FString::Printf(TEXT("correct  %d / %d"), Ok, game::Trainer::kCommandGoal), bReady ? Good : FLinearColor::White, X, Cy, Big, 1.3f);
	DrawText(bReady ? TEXT("Enter: STEP 2 rhythm  (ready!)") : TEXT("Enter: skip to STEP 2 rhythm"), bReady ? Good : Dim, X + 260, Cy + 6,
	         Small, 1.4f);

	DrawKeyStrip(Pawn, Canvas->ClipX * 0.5f, Canvas->ClipY - 120.0f);
	DrawText(TEXT("Enter: STEP 2 rhythm     Backspace: back to the list"), Dim, X, Canvas->ClipY - 44, Small, 1.25f);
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
void AMovePhysHUD::DrawTrainerRhythm(const AMovePhysCharacter& Pawn, const game::Trainer& T)
{
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const game::Combo& C = T.current();
	const game::RhythmRun& R = T.rhythm();
	const game::Trainer::MoveProgress& P = T.progress(T.currentIndex());
	const double TickRate = Pawn.GetMovePhys()->GetTickRate();
	const double Now = Pawn.GetRealTime();
	const double Tau = R.gameTime(Now);
	const float X = 80.0f;
	const float Y = 50.0f;

	// ---- 왼쪽: 제목, 단계, 결과, 칸별 타이밍 ----
	DrawText(TEXT("STEP 2 / 3   RHYTHM"), Dim, X, Y, Small, 1.4f);
	DrawText(UTF8_TO_TCHAR(C.name), MoveColor(C.move), X, Y + 24, Big, 2.0f);
	if (T.stage() == game::Trainer::Stage::Slow)
	{
		DrawText(FString::Printf(TEXT("SLOW MOTION  x%.2f    attempt %d / %d (speeds up)"), R.rate(),
		                         FMath::Min(P.slowAttempts + (R.finished() ? 0 : 1), game::Trainer::kSlowAttempts), game::Trainer::kSlowAttempts),
		         Warn, X, Y + 80, Small, 1.35f);
		DrawText(TEXT("Enter: go to real time now"), Dim, X, Y + 102, Small, 1.2f);
	}
	else
	{
		DrawText(FString::Printf(TEXT("REAL TIME    success %d / %d    streak %d (best %d)"), P.rhythmHits, P.rhythmTries, P.streak,
		                         P.bestStreak),
		         Good, X, Y + 80, Small, 1.35f);
		DrawText(TEXT("Enter: STEP 3 map test"), Dim, X, Y + 102, Small, 1.2f);
	}
	// 커맨드 줄: 레인 왼쪽 기둥(LaneX - 130)까지만. 넘치면 ">" 에서 줄을 바꾼다
	const float TextMaxW = Canvas->ClipX * 0.62f - 150.0f - X;
	const int32 ComboLines = DrawWrapped(ToFString(game::comboText(C)), FLinearColor::White, X, Y + 128, TextMaxW, Small, 1.3f);

	// 준비 / 결과 배너
	const float BannerY = Y + 160.0f + 24.0f * static_cast<float>(ComboLines - 1);
	if (R.finished())
	{
		DrawText(R.success() ? TEXT("SUCCESS!") : TEXT("MISS"), R.success() ? Good : Bad, X, BannerY, Big, 2.2f);
	}
	else if (Tau < 0.0)
	{
		DrawText(FString::Printf(TEXT("GET READY  %.1f"), -Tau / R.rate()), Highlight, X, BannerY + 8, Big, 1.6f);
	}

	// 칸별: 키 / 이상적인 간격 / 허용 창 / 결과 (한 칸에 2~3줄)
	const float TableY = BannerY + 70.0f;
	DrawText(FString::Printf(TEXT("TIMING   (ms = real speed,  t = physics ticks at %.0f Hz)"), TickRate), Dim, X, TableY, Small, 1.1f);
	const float Bottom = Canvas->ClipY - 150.0f;
	const float RowH = FMath::Clamp((Bottom - TableY - 70.0f) / static_cast<float>(FMath::Max<size_t>(C.steps.size(), 1)), 34.0f, 60.0f);
	float Ry = TableY + 24.0f;
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		const game::ComboStep& S = C.steps[i];
		DrawText(FString::Printf(TEXT("%d.  %s"), static_cast<int32>(i + 1), *ToFString(game::stepText(S))), FLinearColor::White, X, Ry, Small, 1.25f);
		const double Gap = i > 0 ? S.time - C.steps[i - 1].time : 0.0;
		const FString GapText = i > 0 ? FString::Printf(TEXT("gap +%.0f ms (%d t)"), Gap * 1000.0, Ticks(Gap, TickRate)) : FString(TEXT("start"));
		DrawText(FString::Printf(TEXT("%s     window -%.0f .. +%.0f ms (-%d .. +%d t)%s"), *GapText, S.early * 1000.0, S.late * 1000.0,
		                         Ticks(S.early, TickRate), Ticks(S.late, TickRate), S.earlyFails ? TEXT("   early = fail") : TEXT("")),
		         FLinearColor(0.6f, 0.85f, 1.0f), X + 24, Ry + 17, Small, 1.0f);
		FString Result;
		for (size_t j = 0; j < S.tokens.size(); ++j)
		{
			const game::TokenResult& Tr = R.result(i, j);
			if (Tr.grade == game::Grade::None) continue;
			if (!Result.IsEmpty()) Result += TEXT("   ");
			Result += FString::Printf(TEXT("%s %s"), UTF8_TO_TCHAR(game::keyName(S.tokens[j].key)), UTF8_TO_TCHAR(game::gradeName(Tr.grade)));
			if (Tr.hasOffset)
			{
				Result += FString::Printf(TEXT(" %+.0fms (%+d t)"), Tr.offset * 1000.0, Ticks(Tr.offset, TickRate));
			}
		}
		if (!Result.IsEmpty() && RowH >= 54.0f)
		{
			DrawText(Result, GradeColor(R.stepGrade(i)), X + 24, Ry + 36, Small, 1.05f);
		}
		Ry += RowH;
	}
	if (Ry + 4.0f < Canvas->ClipY - 175.0f)  // 키 표시줄과 겹치면 생략
	{
		DrawText(UTF8_TO_TCHAR(C.tip), FLinearColor(0.85f, 0.85f, 0.55f), X, Ry + 4, Small, 1.1f);
	}

	// ---- 오른쪽: 세로 레인. 칸이 위에서 아래 NOW 선으로 떨어진다 ----
	// 초록 = 허용 창, 빨강 = 이 앞(위)에서 누르면 실패, 노랑 = 이상적인 순간. 지나간 입력은 NOW 아래로 흘러간다
	const float LaneW = FMath::Clamp(Canvas->ClipX * 0.2f, 260.0f, 420.0f);
	const float LaneX = Canvas->ClipX * 0.62f;
	const float LaneTop = 50.0f;
	const float LaneBottom = Canvas->ClipY - 150.0f;
	const float HitY = LaneTop + (LaneBottom - LaneTop) * 0.72f;
	double Span = 0.3;
	for (const game::ComboStep& S : C.steps)
	{
		Span = FMath::Max(Span, S.windowEnd());
	}
	const float FallH = HitY - LaneTop;
	const float Pps = FMath::Clamp(FallH * 0.75f / static_cast<float>(Span), FallH * 0.35f, FallH * 1.6f);
	auto YOf = [&](double Time) { return HitY - static_cast<float>((Time - Tau) * Pps); };
	auto Band = [&](float Ya, float Yb, const FLinearColor& Color)
	{
		const float Top = FMath::Max(FMath::Min(Ya, Yb), LaneTop);
		const float Bot = FMath::Min(FMath::Max(Ya, Yb), LaneBottom);
		if (Bot > Top)
		{
			DrawRect(Color, LaneX + 6, Top, LaneW - 12, Bot - Top);
		}
	};
	auto InLane = [&](float Yv) { return Yv >= LaneTop && Yv <= LaneBottom; };
	// 칸 사이가 좁으면(휠 연타) 상자를 낮게, 글자를 작게 해서 겹치지 않게 한다
	double MinGap = 1.0;
	for (size_t i = 1; i < C.steps.size(); ++i)
	{
		MinGap = FMath::Min(MinGap, C.steps[i].time - C.steps[i - 1].time);
	}
	const float BoxH = FMath::Clamp(static_cast<float>(MinGap) * Pps - 3.0f, 16.0f, 38.0f);
	const float LabelScale = BoxH >= 30.0f ? 1.05f : (BoxH >= 22.0f ? 0.8f : 0.65f);

	DrawRect(FLinearColor(0.07f, 0.08f, 0.11f, 1.0f), LaneX, LaneTop, LaneW, LaneBottom - LaneTop);
	for (const game::ComboCue& Cue : C.cues)
	{
		const float Cy = YOf(Cue.time);
		if (!InLane(Cy)) continue;
		DrawLine(LaneX, Cy, LaneX + LaneW, Cy, FLinearColor(0.3f, 0.8f, 1.0f, 0.8f), 1.5f);
		DrawText(UTF8_TO_TCHAR(Cue.label), FLinearColor(0.3f, 0.8f, 1.0f), LaneX + LaneW - 70, Cy - 18, Small, 1.05f);
	}
	for (size_t i = 0; i < C.steps.size(); ++i)
	{
		const game::ComboStep& S = C.steps[i];
		const float Ys = YOf(S.windowStart());  // 아래쪽
		const float Ye = YOf(S.windowEnd());    // 위쪽
		const float Yi = YOf(S.time);
		if (Ys < LaneTop - 40 || Ye > LaneBottom + 40) continue;
		if (S.earlyFails)
		{
			Band(YOf(S.windowStart() - game::RhythmRun::kMargin), Ys, FLinearColor(0.8f, 0.2f, 0.2f, 0.25f));
		}
		Band(Ye, Ys, FLinearColor(0.2f, 0.8f, 0.35f, 0.3f));
		if (!InLane(Yi)) continue;
		DrawLine(LaneX + 4, Yi, LaneX + LaneW - 4, Yi, FLinearColor(1.0f, 0.9f, 0.3f, 0.9f), 2.0f);

		const game::Grade G = R.stepGrade(i);
		const FString Label = ToFString(game::stepText(S));
		float Tw = 0.0f;
		float Th = 0.0f;
		GetTextSize(Label, Tw, Th, Big, LabelScale);
		const float Bw = FMath::Min(FMath::Max(80.0f, Tw + 24.0f), LaneW - 12.0f);
		const FLinearColor Fill = G == game::Grade::None ? FLinearColor(0.15f, 0.25f, 0.6f, 0.95f)
		                          : game::isHit(G)       ? FLinearColor(0.12f, 0.5f, 0.25f, 0.95f)
		                                                 : FLinearColor(0.6f, 0.15f, 0.15f, 0.95f);
		DrawRect(Fill, LaneX + (LaneW - Bw) * 0.5f, Yi - BoxH * 0.5f, Bw, BoxH);
		DrawCenteredText(Label, FLinearColor::White, LaneX + LaneW * 0.5f, Yi - Th * 0.5f, Big, LabelScale);
		if (G != game::Grade::None)
		{
			FString Text = UTF8_TO_TCHAR(game::gradeName(G));
			for (size_t j = 0; j < S.tokens.size(); ++j)
			{
				const game::TokenResult& Tr = R.result(i, j);
				if (Tr.hasOffset)
				{
					Text += FString::Printf(TEXT(" %+.0fms"), Tr.offset * 1000.0);
					break;
				}
			}
			DrawText(Text, GradeColor(G), LaneX + LaneW + 12, Yi - 10, Small, 1.25f);
		}
	}
	// 판정선
	DrawLine(LaneX - 16, HitY, LaneX + LaneW + 16, HitY, FLinearColor::White, 4.0f);
	DrawText(TEXT("NOW"), FLinearColor::White, LaneX - 56, HitY - 10, Small, 1.2f);

	// 사용자가 누른 키: 레인 왼쪽 옆 기둥 (같은 시간 축)
	const float MarkX = LaneX - 130.0f;
	DrawRect(FLinearColor(0.07f, 0.08f, 0.11f, 1.0f), MarkX, LaneTop, 110.0f, LaneBottom - LaneTop);
	DrawText(TEXT("your keys"), Dim, MarkX + 8, LaneBottom - 22, Small, 1.0f);
	const std::array<bool, game::kKeyCount> ReleaseKeys = game::releaseKeysOf(C);
	for (const game::RhythmRun::Mark& M : R.marks())
	{
		if (!M.down && !ReleaseKeys[game::index(M.key)]) continue;
		const float My = YOf(M.gameTime);
		if (!InLane(My)) continue;
		const FLinearColor Mc = M.down ? FLinearColor::White : Warn;
		DrawLine(MarkX + 90, My, MarkX + 110, My, Mc, 2.0f);
		DrawText(M.down ? FString(UTF8_TO_TCHAR(game::keyName(M.key))) : FString::Printf(TEXT("-%s"), UTF8_TO_TCHAR(game::keyName(M.key))), Mc,
		         MarkX + 6, My - 9, Small, 1.0f);
	}

	DrawKeyStrip(Pawn, Canvas->ClipX * 0.5f, Canvas->ClipY - 120.0f);
	DrawText(TEXT("Press each key when its box falls onto the NOW line.     Enter: next     Backspace: back to the list"), Dim, X,
	         Canvas->ClipY - 44, Small, 1.25f);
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

	const FString Name = C ? FString(UTF8_TO_TCHAR(C->name)) : FString(TEXT("FREE RUN"));
	const FString Command = C ? ToFString(game::comboText(*C)) : FString(TEXT("guide lanes: 1-9, 0      courses: ]"));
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
	DrawText(TEXT("STEP 3 / 3   MAP TEST  -  practiced moves"), Dim, X + 16, Y + 10, Small, 1.2f);
	DrawText(TEXT("Backspace: trainer"), Dim, X + W - 150, Y + 10, Small, 1.1f);

	const double SimTime = Movement.GetSimTime();
	float Ry = Y + 38.0f;
	if (Shown.empty())
	{
		DrawText(TEXT("No practiced moves yet - finish a REAL TIME rhythm attempt in the trainer"), Warn, X + 16, Ry, Small, 1.25f);
	}
	for (size_t i : Shown)
	{
		const game::Combo& C = T.combos()[i];
		const double Last = Tracker.lastTime(C.move);
		if (Last >= 0.0 && SimTime - Last < game::kJudgementTime)
		{
			DrawRect(FLinearColor(0.15f, 0.55f, 0.25f, 0.6f), X + 6, Ry - 3, W - 12, 26);  // 방금 성공
		}
		DrawText(UTF8_TO_TCHAR(C.name), MoveColor(C.move), X + 16, Ry, Small, 1.35f);
		DrawText(ToFString(game::comboText(C)), FLinearColor::White, X + 190, Ry, Small, 1.35f);
		const int32 Count = Tracker.count(C.move);
		DrawText(FString::Printf(TEXT("x%d"), Count), Count > 0 ? Good : Dim, X + W - 60, Ry, Small, 1.35f);
		Ry += 28.0f;
	}

	const float Ky = Y + 40.0f + RowsH + 6.0f;
	DrawText(TEXT("YOUR KEYS"), Dim, X + 16, Ky, Small, 1.1f);
	DrawInputGroups(game::groupInputs(Pawn.GetKeyEvents(), ReleaseKeys), X + 16, Ky + 18, X + W - 16, Pawn.GetRealTime());
}