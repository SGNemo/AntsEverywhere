#include "AntCameraPawn.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"

AAntCameraPawn::AAntCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Kamera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(40.f);
}

FAntText AAntCameraPawn::SideName(int32 S)
{
	static const FAntText Names[] = { AE_TEXT("Vorne", "Front"), AE_TEXT("Links", "Left"), AE_TEXT("Hinten", "Back"), AE_TEXT("Rechts", "Right"), AE_TEXT("Oben", "Top") };
	return Names[FMath::Clamp(S, 0, 4)];
}

int32 AAntCameraPawn::Side() const
{
	if (Pitch > 55.f) return 4;
	return HorizontalSide();
}

int32 AAntCameraPawn::HorizontalSide() const
{
	float Y = FMath::Fmod(Yaw, 360.f);
	if (Y < 0.f) Y += 360.f;
	return FMath::RoundToInt(Y / 90.f) % 4;
}

void AAntCameraPawn::SnapToSide(int32 S)
{
	const float Want = S * 90.f;
	Yaw += FMath::FindDeltaAngleDegrees(Yaw, Want);
	Pitch = 5.f;
}

void AAntCameraPawn::SnapToTop()
{
	Yaw = FMath::RoundToFloat(Yaw / 90.f) * 90.f;
	Pitch = 85.f;
}

void AAntCameraPawn::Rotate(float DYaw, float DPitch)
{
	Yaw += DYaw;
	Pitch = FMath::Clamp(Pitch + DPitch, -20.f, 85.f);
}

void AAntCameraPawn::Zoom(float Factor) { Distance = FMath::Clamp(Distance * Factor, MinDistance, MaxDistance); }

void AAntCameraPawn::ResetView(const FVector& Center, float Dist)
{
	Target = Center;
	Distance = Dist;
	Yaw = FMath::RoundToFloat(Yaw / 90.f) * 90.f;
	Pitch = 12.f;
}

void AAntCameraPawn::FrameBlock(const FVector& Center, const FVector& Size, float BaseZ)
{
	float Aspect = 16.f / 9.f;
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D View(0.0, 0.0);
		GEngine->GameViewport->GetViewportSize(View);
		if (View.X > 1.0 && View.Y > 1.0) Aspect = (float)(View.X / View.Y);
	}
	const float TanX = FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5f)); // FieldOfView gilt waagrecht
	const float ForHeight = (float)Size.Z * 0.55f * Aspect / TanX; // 10 % Rand
	const float ForWidth = (float)Size.Y * 0.55f / TanX;
	const float Dist = FMath::Max(ForHeight, ForWidth) + (float)Size.X * 0.5f; // die vordere Scheibe steht näher
	ResetView(FVector(Center.X, Center.Y, BaseZ + Size.Z * 0.47f), FMath::Clamp(Dist, MinDistance, MaxDistance));
}

void AAntCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFirst)
	{
		CurYaw = Yaw; CurPitch = Pitch; CurDistance = Distance; CurTarget = Target;
		bFirst = false;
	}
	const float K = 1.f - FMath::Exp(-12.f * DeltaSeconds);
	CurYaw += FMath::FindDeltaAngleDegrees(CurYaw, Yaw) * K;
	CurPitch = FMath::Lerp(CurPitch, Pitch, K);
	CurDistance = FMath::Lerp(CurDistance, Distance, K);
	CurTarget = FMath::Lerp(CurTarget, Target, K);

	// Wie Unity: Kamera auf Kreisbahn, yaw 0 = vor der vorderen Scheibe (Unreal -X), yaw 90 = links (Unreal -Y)
	const float P = FMath::DegreesToRadians(CurPitch), Y = FMath::DegreesToRadians(CurYaw);
	// Simulations-Achsen: x = -d cos p sin y, y = d sin p, z = -d cos p cos y  =>  Unreal (z, x, y)
	const FVector Offset(-CurDistance * FMath::Cos(P) * FMath::Cos(Y), -CurDistance * FMath::Cos(P) * FMath::Sin(Y), CurDistance * FMath::Sin(P));
	const FVector Pos = CurTarget + Offset;
	SetActorLocationAndRotation(Pos, FRotationMatrix::MakeFromX(CurTarget - Pos).Rotator());
	UpdateDepthOfField(DeltaSeconds);
}

void AAntCameraPawn::UpdateDepthOfField(float DeltaSeconds)
{
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;
	PP.bOverride_DepthOfFieldFocalDistance = bDepthOfField;
	PP.bOverride_DepthOfFieldFstop = bDepthOfField;
	PP.bOverride_DepthOfFieldSensorWidth = bDepthOfField;
	if (!bDepthOfField) return;
	const float Want = FocusDistance > 0.f ? FocusDistance : CurDistance;
	CurFocus = CurFocus <= 0.f ? Want : FMath::Lerp(CurFocus, Want, 1.f - FMath::Exp(-6.f * DeltaSeconds));
	PP.DepthOfFieldFocalDistance = FMath::Max(CurFocus, 0.5f);
	// Nah dran (wenige cm) wie ein Makro-Objektiv: geringe Schärfentiefe; weiter weg fast alles scharf
	PP.DepthOfFieldFstop = FMath::GetMappedRangeValueClamped(FVector2f(3.f, 60.f), FVector2f(5.6f, 22.f), CurFocus);
	PP.DepthOfFieldSensorWidth = 36.f;
}
