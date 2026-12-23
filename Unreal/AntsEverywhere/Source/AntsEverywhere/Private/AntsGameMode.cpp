#include "AntsGameMode.h"
#include "AntCameraPawn.h"
#include "AntPlayerController.h"
#include "AntTerrarium.h"
#include "EngineUtils.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"

AAntsGameMode::AAntsGameMode()
{
	DefaultPawnClass = AAntCameraPawn::StaticClass();
	PlayerControllerClass = AAntPlayerController::StaticClass();
}

void AAntsGameMode::StartPlay()
{
	UWorld* W = GetWorld();
	bool bHasTerrarium = false, bHasLight = false;
	for (TActorIterator<AAntTerrarium> It(W); It; ++It) bHasTerrarium = true;
	for (TActorIterator<ADirectionalLight> It(W); It; ++It) bHasLight = true;
	for (TActorIterator<ASkyLight> It(W); It; ++It) bHasLight = true;
	if (!bHasTerrarium)
		W->SpawnActor<AAntTerrarium>(AAntTerrarium::StaticClass(), FTransform::Identity);
	if (!bHasLight)
	{
		// Leere Karte: wenigstens Licht, damit man etwas sieht (die richtige Szene baut das Aufbau-Skript)
		ADirectionalLight* Sun = W->SpawnActor<ADirectionalLight>(ADirectionalLight::StaticClass(), FTransform(FRotator(-40.f, 35.f, 0.f), FVector(0, 0, 50)));
		if (Sun && Sun->GetLightComponent()) Sun->GetLightComponent()->SetIntensity(5.f); // GetComponent() gibt es nur im Editor
		ASkyLight* Sky = W->SpawnActor<ASkyLight>(ASkyLight::StaticClass(), FTransform(FVector(0, 0, 60)));
		if (Sky && Sky->GetLightComponent())
		{
			Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
			Sky->GetLightComponent()->bRealTimeCapture = true;
			Sky->GetLightComponent()->SetIntensity(1.f);
		}
	}
	Super::StartPlay();
}
