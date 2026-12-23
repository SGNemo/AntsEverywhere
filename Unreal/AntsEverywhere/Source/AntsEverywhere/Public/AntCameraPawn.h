// Kamera, die um das Terrarium kreist (wie TerrariumCamera.cs im Unity-Prototyp).
// Seiten: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 von oben.
#pragma once
#include "CoreMinimal.h"
#include "AntLang.h"
#include "GameFramework/Pawn.h"
#include "AntCameraPawn.generated.h"

class UCameraComponent;

UCLASS()
class ANTSEVERYWHERE_API AAntCameraPawn : public APawn
{
	GENERATED_BODY()
public:
	AAntCameraPawn();

	/// Zielpunkt in Weltkoordinaten, Abstand in cm, Winkel in Grad (yaw 0 = von vorne, pitch > 0 = von oben).
	FVector Target = FVector::ZeroVector;
	float Distance = 45.f;
	float Yaw = 0.f;
	float Pitch = 12.f;
	float MinDistance = 0.8f; // cm: so nah wie eine Makro-Lupe an der Scheibe
	float MaxDistance = 150.f;

	int32 Side() const;
	int32 HorizontalSide() const;
	void SnapToSide(int32 S);
	void SnapToTop();
	void Rotate(float DYaw, float DPitch);
	void Zoom(float Factor);
	void Pan(const FVector& WorldDelta) { Target += WorldDelta; }
	void ResetView(const FVector& Center, float Dist);
	/// Ganzes Becken im Bild (Höhe und Breite), auch bei hoher Erde oder breitem Fenster. BaseZ = Unterkante.
	void FrameBlock(const FVector& Center, const FVector& Size, float BaseZ);

	/// Makro-Unschärfe wie mit einem echten Makro-Objektiv: scharf ist, was in der Bildmitte liegt.
	bool bDepthOfField = false;
	/// Abstand (cm) zur Stelle in der Bildmitte; 0 = unbekannt (dann Abstand zum Zielpunkt).
	void SetFocus(float Cm) { FocusDistance = Cm; }

	virtual void Tick(float DeltaSeconds) override;
	UCameraComponent* GetCamera() const { return Camera; }

	static FAntText SideName(int32 S);

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	float CurYaw = 0.f, CurPitch = 12.f, CurDistance = 45.f;
	FVector CurTarget = FVector::ZeroVector;
	bool bFirst = true;
	float FocusDistance = 0.f, CurFocus = 0.f;
	void UpdateDepthOfField(float DeltaSeconds);
};
