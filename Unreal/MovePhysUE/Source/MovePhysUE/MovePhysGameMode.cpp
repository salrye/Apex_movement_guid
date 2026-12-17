#include "MovePhysGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "MovePhysCharacter.h"
#include "MovePhysHUD.h"
#include "MovePhysTestMap.h"

AMovePhysGameMode::AMovePhysGameMode()
{
	DefaultPawnClass = AMovePhysCharacter::StaticClass();
	HUDClass = AMovePhysHUD::StaticClass();
}

void AMovePhysGameMode::StartPlay()
{
	UWorld* World = GetWorld();

	// 테스트 맵 (플레이어 BeginPlay 보다 먼저 만들어 둔다)
	if (AMovePhysTestMap* Map = World->SpawnActor<AMovePhysTestMap>())
	{
		Map->Build();
	}

	// 조명: 빈 맵이므로 해·하늘·대기를 런타임에 배치 (모두 Movable)
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-50.0, 35.0, 0.0)))
	{
		Sun->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* SunLight = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
		{
			SunLight->SetAtmosphereSunLight(true);
			// 디렉셔널 라이트가 둘(해 + 보조광)이라 포워드 셰이딩·반투명·볼류메트릭 포그에 쓸 하나를 정해 준다: 해가 우선
			SunLight->SetForwardShadingPriority(1);
			// 그림자 끔: 벽 한쪽에 진하게 지는 그림자가 형태 보기를 방해해서 (면의 밝기 차이는 남겨 형태는 보이게)
			SunLight->SetCastShadows(false);
		}
	}
	// 보조광: 해 반대편에서 약하게 비춰 그늘진 면도 형태가 보이게 한다 (그림자 없음)
	if (ADirectionalLight* Fill = World->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-30.0, 215.0, 0.0)))
	{
		Fill->SetMobility(EComponentMobility::Movable);
		if (UDirectionalLightComponent* FillDir = Cast<UDirectionalLightComponent>(Fill->GetLightComponent()))
		{
			FillDir->SetForwardShadingPriority(0);
		}
		if (ULightComponent* FillLight = Fill->GetLightComponent())
		{
			FillLight->SetIntensity(3.0f);
			FillLight->SetCastShadows(false);
		}
	}
	World->SpawnActor<ASkyAtmosphere>();
	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>())
	{
		USkyLightComponent* SkyLight = Sky->GetLightComponent();
		SkyLight->SetMobility(EComponentMobility::Movable);
		SkyLight->SetCastShadows(false);
		SkyLight->bRealTimeCapture = true;
		SkyLight->RecaptureSky();
	}

	Super::StartPlay();
}
