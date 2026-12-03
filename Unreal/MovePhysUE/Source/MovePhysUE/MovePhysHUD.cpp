#include "MovePhysHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "MovePhysCharacter.h"
#include "MovePhysMovementComponent.h"
#include "MovePhysUnits.h"

namespace
{
	const TCHAR* StateText(const movephys::Player& P)
	{
		if (P.sliding) return TEXT("SLIDE");
		if (!P.onGround) return P.crouched ? TEXT("AIR (crouch)") : TEXT("AIR");
		return P.crouched ? TEXT("CROUCH") : TEXT("GROUND");
	}

	FLinearColor StateColor(const movephys::Player& P)
	{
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

	DrawSpeedGraph(Movement, 24.0f, Canvas->ClipY - 150.0f, 420.0f, 126.0f);
	DrawHelp(Canvas->ClipX - 340.0f, 150.0f);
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
		TEXT("1-7               areas (7 = ramps)"),
		TEXT("R  respawn   V  3rd person"),
		TEXT("T  slow x0.25   P  pause"),
		TEXT("F2 physics tick rate"),
		TEXT("Esc (editor)  stop play"),
	};
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), X - 10, Y - 8, 330, UE_ARRAY_COUNT(Lines) * 18.0f + 16);
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		DrawText(Lines[i], FLinearColor(0.92f, 0.92f, 0.92f), X, Y + i * 18.0f, GEngine->GetSmallFont(), 1.0f);
	}
}
