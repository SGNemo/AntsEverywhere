#include "AntCameraPawn.h"
#include "Camera/CameraComponent.h"

AAntCameraPawn::AAntCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Kamera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(40.f);
}

const TCHAR* AAntCameraPawn::SideName(int32 S)
{
	static const TCHAR* Names[] = { TEXT("Vorne"), TEXT("Links"), TEXT("Hinten"), TEXT("Rechts"), TEXT("Oben") };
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
}
