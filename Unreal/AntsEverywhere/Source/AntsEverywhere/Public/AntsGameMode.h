// Spielregeln: Kamera-Pawn + Bedienung, und ein Terrarium in jeder Karte (wird erzeugt, falls keins da ist).
#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AntsGameMode.generated.h"

UCLASS()
class ANTSEVERYWHERE_API AAntsGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	AAntsGameMode();
	virtual void StartPlay() override;
};
