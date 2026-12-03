// 1인칭 플레이어. 입력을 읽어 MovePhys 이동 컴포넌트에 넘기고, 카메라만 다룬다.
// 이동 물리는 전부 UMovePhysMovementComponent(= movephys 엔진)가 계산한다.
//
// 입력 에셋 없이 키를 직접 읽는다 (raylib 샌드박스와 같은 키 배치).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"

#include "MovePhysCharacter.generated.h"

class UCameraComponent;
class UMovePhysMovementComponent;

UCLASS()
class MOVEPHYSUE_API AMovePhysCharacter : public APawn
{
	GENERATED_BODY()

public:
	AMovePhysCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UMovePhysMovementComponent* GetMovePhys() const { return Movement; }
	bool IsThirdPerson() const { return bThirdPerson; }
	FString GetAreaName() const;

	/// 마우스 감도 (도 / 마우스 이동량)
	UPROPERTY(EditAnywhere, Category = "MovePhys")
	float MouseSensitivity = 0.07f;

private:
	void HandleKeys(class APlayerController* PC);
	void RespawnAt(int32 Index);
	void UpdateCamera();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UMovePhysMovementComponent> Movement;

	double ViewYaw = 0.0;
	double ViewPitch = 0.0;
	bool bThirdPerson = false;
	int32 SpawnIndex = 0;
	int32 TickRateIndex = 0;
};
