// Kamera, die um das Terrarium kreist (wie TerrariumCamera.cs im Unity-Prototyp).
// Seiten: 0 vorne, 1 links, 2 hinten, 3 rechts, 4 von oben.
#pragma once
#include "CoreMinimal.h"
#include "AntLang.h"
#include "GameFramework/Pawn.h"
#include "AntCameraPawn.generated.h"

class UCameraComponent;
class UPointLightComponent;

/// Orbit = um das Terrarium kreisen, Fly = frei fliegen, Ride = auf einer Ameise mitlaufen.
enum class EAntCamMode : uint8 { Orbit, Fly, Ride };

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
	/// Startansicht in der Natur: flach über die Landschaft mit dem Wald dahinter, unten im Bild noch ein Stück Erdwand
	void FrameLandscape(const FVector& Center, const FVector& Size, float GroundZ);
	bool AtLandscape() const { return bLandscape && Target.Equals(LandscapeTarget, 0.01); }
	/// Nestlicht geht an: sanft so nah heran, dass die Kammern das Bild füllen (nie weiter weg als jetzt). LeaveNest fährt
	/// zurück, wenn der Spieler die Kamera inzwischen nicht selbst verschoben hat.
	/// Down = Blick nach unten in Grad. Geht der Spieler zu einer anderen Seite, wird sie dort noch einmal gerufen.
	/// Turn = von dieser Seite aus herumgerückt (Grad), um an Bach oder Pflanze vorbeizusehen.
	void FrameNest(const FBox& Rooms, float Down, int32 InSide, float Turn);
	/// Eine Seite wurde angewählt, während das Nest offen ist: FrameNest noch einmal rufen.
	bool WantsNest() const { return bWantNest; }
	/// Der Spieler dreht gerade selbst: nicht dazwischenfahren.
	bool IsTurning() const { return TurnedFor > 0.f; }
	void LeaveNest();
	/// Ein Stück zurück, je Bild gerufen, bis die Kamera aus der Erde heraus ist.
	void BackOut();
	/// Näher als so (cm) steckte die Kamera in der Erde; 0 = frei.
	void SetFloor(float Cm) { FloorDistance = Cm; }
	/// Schwächere Unschärfe im geöffneten Nest: ganz nah war sonst alles verschwommen.
	float NestBlur = 1.f;

	/// Makro-Unschärfe wie in einem Naturfilm: nah dran verschwimmt, was nicht in der Schärfe liegt; das ganze Becken
	/// bleibt scharf. Scharf ist die Ameise in der Bildmitte, sonst der Boden dort (AntMacroLens.h).
	bool bDepthOfField = true;
	/// 1 = Vorgabe, 0 = aus, bis 3 (Konsole: ant.makro)
	float MacroStrength = 1.f;
	/// Abstand (cm) zur Stelle in der Bildmitte; 0 = unbekannt (dann Abstand zum Zielpunkt).
	/// Near bis Far (cm) sollen scharf bleiben, 0 = nur die Schärfeebene.
	void SetFocus(float Cm, float Near = 0.f, float Far = 0.f) { FocusDistance = Cm; FocusHalf = FMath::Max(Far - Near, 0.f) * 0.5f; }

	EAntCamMode Mode() const { return CamMode; }
	/// Umschalten; der freie Flug beginnt dort, wo die Kamera gerade ist.
	void SetMode(EAntCamMode M);
	/// Freier Flug: Blick in Grad, Tempo in cm/s (Mausrad).
	float FlyYaw = 0.f, FlyPitch = 0.f, FlySpeed = 2.5f;
	/// Freier Flug: hierher, Blick auf At, Bildwinkel waagrecht in Grad (Prüfbilder).
	void LookFrom(const FVector& Eye, const FVector& At, float Fov);
	/// Lage beim Mitlaufen (vom Terrarium je Bild gesetzt), Back = Abstand hinter der Ameise (cm).
	void ShowRide(const FVector& Pos, const FRotator& Rot, float Back);
	/// Lämpchen an der Kamera, 0..1 (unter der Erde).
	void SetHeadLamp(float Amount);

	virtual void Tick(float DeltaSeconds) override;
	virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) override;
	UCameraComponent* GetCamera() const { return Camera; }

	static FAntText SideName(int32 S);

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UPointLightComponent> HeadLamp;
	EAntCamMode CamMode = EAntCamMode::Orbit;
	float RideFocus = 0.3f;
	bool bAtNest = false;
	float NestFov = 40.f, FloorDistance = 0.f;
	FVector LandscapeTarget = FVector::ZeroVector;
	bool bLandscape = false;
	FVector NestTarget = FVector::ZeroVector, TargetBefore = FVector::ZeroVector;
	float DistanceBefore = 45.f, PitchBefore = 12.f, NestPitch = 0.f, NestYaw = 0.f, TurnedFor = 0.f;
	int32 NestSide = -1;
	bool bWantNest = false;
	float CurYaw = 0.f, CurPitch = 12.f, CurDistance = 45.f;
	FVector CurTarget = FVector::ZeroVector;
	bool bFirst = true;
	float FocusDistance = 0.f, CurFocus = 0.f;
	float FocusHalf = 0.f, CurHalf = 0.f; // halbe Tiefe des scharfen Bereichs (cm)
	void UpdateDepthOfField(float DeltaSeconds);
};
