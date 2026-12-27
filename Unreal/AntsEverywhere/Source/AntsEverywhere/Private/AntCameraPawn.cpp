#include "AntCameraPawn.h"
#include "AntMacroLens.h"
#include "AntRideCam.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"

AAntCameraPawn::AAntCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Kamera"));
	RootComponent = Camera;
	Camera->SetFieldOfView(40.f);
	HeadLamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Stirnlampe"));
	HeadLamp->SetupAttachment(Camera);
	HeadLamp->SetRelativeLocation(FVector(0.0, 0.04, 0.05)); // etwas neben der Kamera, sonst wirkt alles flach
	HeadLamp->SetIntensityUnits(ELightUnits::Unitless);
	HeadLamp->SetUseInverseSquaredFalloff(false);
	HeadLamp->SetLightFalloffExponent(4.f);
	HeadLamp->SetLightColor(FLinearColor(1.f, 0.90f, 0.78f));
	HeadLamp->SetAttenuationRadius(4.f);
	HeadLamp->SetSourceRadius(0.05f);
	HeadLamp->SetCastShadows(true); // Schatten unter Körpern und Füßen, sonst schweben sie
	HeadLamp->SetVisibility(false);
}

void AAntCameraPawn::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
	Super::CalcCamera(DeltaTime, OutResult);
	// Nur für dieses Bild. Der Befehl r.SetNearClipPlane lässt nichts unter 1 cm zu und verstellt auch die normale Ansicht;
	// sonst gelten die 0,2 cm aus DefaultEngine.ini.
	if (CamMode != EAntCamMode::Orbit) OutResult.PerspectiveNearClipPlane = AntCam::NearClip;
	// Am offenen Nest: Halme und Wurzeln dicht vor der Linse bleiben weg, sie verdeckten von rechts das ganze Bild (PC-Runde 25)
	else if (bAtNest && CurPitch > 20.f) OutResult.PerspectiveNearClipPlane = FMath::Clamp(0.35f * CurDistance, 0.2f, 4.f);
}

void AAntCameraPawn::SetMode(EAntCamMode M)
{
	if (M == CamMode) return;
	if (M == EAntCamMode::Fly)
	{
		const FRotator R = GetActorRotation();
		FlyYaw = (float)R.Yaw;
		FlyPitch = FMath::Clamp((float)FRotator::NormalizeAxis(R.Pitch), -85.f, 85.f);
	}
	CamMode = M;
	CurFocus = 0.f;
	Camera->SetFieldOfView(M == EAntCamMode::Orbit ? 40.f : M == EAntCamMode::Fly ? AntCam::FlyFov : AntCam::RideFov);
	if (M == EAntCamMode::Orbit) SetHeadLamp(0.f);
}

void AAntCameraPawn::LookFrom(const FVector& Eye, const FVector& At, float Fov)
{
	const FRotator R = (At - Eye).Rotation();
	FlyYaw = (float)R.Yaw;
	FlyPitch = FMath::Clamp((float)R.Pitch, -89.f, 89.f);
	Camera->SetFieldOfView(Fov);
	SetActorLocationAndRotation(Eye, FRotator(FlyPitch, FlyYaw, 0.f));
	CurFocus = 0.f;
}

void AAntCameraPawn::ShowRide(const FVector& Pos, const FRotator& Rot, float Back)
{
	RideFocus = AntCam::RideFocusCm + Back;
	if (CamMode == EAntCamMode::Ride) SetActorLocationAndRotation(Pos, Rot);
}

void AAntCameraPawn::SetHeadLamp(float Amount)
{
	// Gleichmäßig hell statt mit dem Quadrat des Abstands: sonst brannte aus, was der Kamera nah war (PC-Runde 23)
	HeadLamp->SetIntensity(1.9f * Amount);
	if (HeadLamp->IsVisible() != (Amount > 0.f)) HeadLamp->SetVisibility(Amount > 0.f);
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
	// Am Nest ist die Kamera vielleicht nur zur Seite gerückt, um an Bach oder Pflanze vorbeizusehen: Das ist kein Seitenwechsel
	if (bAtNest && NestSide >= 0 && FMath::Abs(FMath::FindDeltaAngleDegrees(Yaw, NestYaw)) < 35.f) return NestSide;
	float Y = FMath::Fmod(Yaw, 360.f);
	if (Y < 0.f) Y += 360.f;
	return FMath::RoundToInt(Y / 90.f) % 4;
}

void AAntCameraPawn::SnapToSide(int32 S)
{
	const float Want = S * 90.f;
	Yaw += FMath::FindDeltaAngleDegrees(Yaw, Want);
	if (!bAtNest) Pitch = 5.f; // am offenen Nest richtet FrameNest sie gleich neu aus, flach schwenkte sie durch die Erde
	NestSide = -1;
	bWantNest = bAtNest;
}

void AAntCameraPawn::SnapToTop()
{
	Yaw = HorizontalSide() * 90.f;
	NestSide = -1;
	Pitch = 85.f;
}

void AAntCameraPawn::Rotate(float DYaw, float DPitch)
{
	Yaw += DYaw;
	if (DYaw != 0.f) TurnedFor = 0.5f;
	Pitch = FMath::Clamp(Pitch + DPitch, -20.f, 85.f);
}

void AAntCameraPawn::Zoom(float Factor) { Distance = FMath::Clamp(Distance * Factor, MinDistance, MaxDistance); }

void AAntCameraPawn::ResetView(const FVector& Center, float Dist)
{
	Target = Center;
	Distance = Dist;
	Yaw = FMath::RoundToFloat(Yaw / 90.f) * 90.f;
	Pitch = 12.f;
	bLandscape = false;
}

void AAntCameraPawn::FrameLandscape(const FVector& Center, const FVector& Size, float GroundZ)
{
	// 6 Grad: Der obere Bildrand liegt knapp über dem Horizont, so steht hinter den Pflanzen der Wald. Die Ansicht auf das
	// ganze Becken zeigte zu vier Fünfteln Erdwand (PC-Runde 22)
	const float TanX = FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * 0.5f));
	ResetView(FVector(Center.X, Center.Y, GroundZ + 2.5f), FMath::Clamp((float)Size.Y * 0.5f / TanX + (float)Size.X * 0.5f, MinDistance, MaxDistance));
	Pitch = 6.f;
	LandscapeTarget = Target;
	bLandscape = true;
}

void AAntCameraPawn::FrameNest(const FBox& Rooms, float Down, int32 InSide, float Turn)
{
	bWantNest = false;
	if (CamMode != EAntCamMode::Orbit || !Rooms.IsValid) return;
	// Hat der Spieler die Kamera seit dem ersten Mal selbst verschoben oder schaut er von oben, bleibt sie, wo sie ist
	if (bAtNest ? !Target.Equals(NestTarget, 0.01) : Pitch > 55.f) return;
	const float TanX = FMath::Tan(FMath::DegreesToRadians(20.f));
	const FVector Half = Rooms.GetExtent();
	const float Round = InSide * 90.f + Turn;
	const float Co = FMath::Abs(FMath::Cos(FMath::DegreesToRadians(Round))), Si = FMath::Abs(FMath::Sin(FMath::DegreesToRadians(Round)));
	const float Wide = (float)Half.Y * Co + (float)Half.X * Si, Deep = (float)Half.X * Co + (float)Half.Y * Si;
	// Schräg von oben auf die Böden der Kammern; Rand ringsum, damit die Bruchfläche mit im Bild ist (16:9 reicht hier als Annahme)
	const float High = (float)Half.Z * FMath::Cos(FMath::DegreesToRadians(Down)) + Deep * FMath::Sin(FMath::DegreesToRadians(Down));
	const float Across = FMath::Max3(Wide * 1.2f, High * 1.2f * 16.f / 9.f, 1.7f);
	// Nicht näher als 6 cm: Eine junge Kammer füllt das Bild von dort aus nur mit längerer Brennweite (PC-Runde 23: klein und dunkel)
	const float Dist = FMath::Max(Across / TanX, 6.f);
	NestFov = FMath::Clamp(2.f * FMath::RadiansToDegrees(FMath::Atan(Across / Dist)), 16.f, 40.f);
	if (!bAtNest) { TargetBefore = Target; DistanceBefore = Distance; PitchBefore = Pitch; }
	Pitch = NestPitch = Down;
	Yaw = NestYaw = Yaw + FMath::FindDeltaAngleDegrees(Yaw, Round);
	NestSide = InSide;
	Target = NestTarget = Rooms.GetCenter();
	Distance = FMath::Clamp(Dist, MinDistance, MaxDistance);
	bAtNest = true;
}

void AAntCameraPawn::LeaveNest()
{
	if (bAtNest && Target.Equals(NestTarget, 0.01)) 
	{
		Target = TargetBefore; Distance = DistanceBefore;
		if (FMath::IsNearlyEqual(Pitch, NestPitch, 0.01f)) Pitch = PitchBefore;
		if (NestSide >= 0 && FMath::IsNearlyEqual(Yaw, NestYaw, 0.01f)) Yaw += FMath::FindDeltaAngleDegrees(Yaw, NestSide * 90.f);
	}
	NestSide = -1;
	bWantNest = false;
	bAtNest = false;
}

void AAntCameraPawn::BackOut() { Distance = FMath::Clamp(FMath::Max(Distance, CurDistance + 6.f), MinDistance, MaxDistance); }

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
	TurnedFor = FMath::Max(TurnedFor - DeltaSeconds, 0.f);
	if (bFirst)
	{
		CurYaw = Yaw; CurPitch = Pitch; CurDistance = Distance; CurTarget = Target;
		bFirst = false;
	}
	if (CamMode != EAntCamMode::Orbit)
	{
		if (CamMode == EAntCamMode::Fly) SetActorRotation(FRotator(FlyPitch, FlyYaw, 0.f));
		UpdateDepthOfField(DeltaSeconds);
		return;
	}
	const float K = 1.f - FMath::Exp(-12.f * DeltaSeconds);
	CurYaw += FMath::FindDeltaAngleDegrees(CurYaw, Yaw) * K;
	CurPitch = FMath::Lerp(CurPitch, Pitch, K);
	CurDistance = FMath::Lerp(CurDistance, FMath::Max(Distance, FloorDistance), K);
	Camera->SetFieldOfView(FMath::Lerp(Camera->FieldOfView, bAtNest ? NestFov : 40.f, K));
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
	const float Want = CamMode == EAntCamMode::Ride ? RideFocus : FocusDistance > 0.f ? FocusDistance : CamMode == EAntCamMode::Fly ? 5.f : CurDistance;
	// Aus Ameisensicht ohne Unschärfe: so dicht vor der Linse zeichnet Unreals Tiefenunschärfe schwarze, gezackte Ränder und
	// lange Fäden um Fühler und Halme (PC-Runde 21, Schalter einzeln geprüft: nur ShowFlag.DepthOfField 0 half).
	const float Strength = CamMode == EAntCamMode::Ride ? 0.f : MacroStrength * NestBlur;
	CurFocus = CurFocus <= 0.f ? Want : FMath::Lerp(CurFocus, Want, 1.f - FMath::Exp(-6.f * DeltaSeconds));
	// Der scharfe Bereich wandert mit der Schärfe mit: beide weich, sonst pumpte die Unschärfe, wenn eine Ameise dazukommt
	// Größer wird er rasch (die neue Ameise soll scharf sein), kleiner nur langsam: Läuft eine Nachbarin kurz durchs Bild,
	// bleibt der Hintergrund ruhig.
	CurHalf = FMath::Lerp(CurHalf, FocusHalf, 1.f - FMath::Exp((FocusHalf > CurHalf ? -4.f : -0.8f) * DeltaSeconds));
	const float Mid = 0.5f * (CurFocus + FMath::Sqrt(CurFocus * CurFocus + 4.f * CurHalf * CurHalf)); // Mitte des Bereichs mit Focus() = CurFocus
	const AntMacro::Range Sharp{ Mid - CurHalf, Mid + CurHalf };
	const AntMacro::Lens L = AntMacro::For(CurFocus, Camera->FieldOfView, bDepthOfField ? Strength : 0.f, Sharp);
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	Camera->PostProcessBlendWeight = 1.f;
	// Bewegungsunschärfe aus: Aus Spielentfernung ist eine Ameise nur rund 25 Bildpunkte dick, schon 10 Bildpunkte Unschärfe
	// machen eine Läuferin durchscheinend (PC-Runde 23, mit r.MotionBlurQuality 0 war sie deckend). Das Intro hat eigene Werte.
	// Zum Vergleich im Spiel: r.MotionBlur.Amount 0.2 und r.MotionBlur.Max 0.5 (Stand bis Runde 23).
	PP.bOverride_MotionBlurAmount = true;
	PP.bOverride_MotionBlurMax = true;
	PP.bOverride_MotionBlurTargetFPS = true;
	PP.MotionBlurAmount = 0.f;
	PP.MotionBlurMax = 0.f;
	PP.MotionBlurTargetFPS = 60;
	PP.bOverride_DepthOfFieldFocalDistance = L.bOn;
	PP.bOverride_DepthOfFieldFstop = L.bOn;
	PP.bOverride_DepthOfFieldSensorWidth = L.bOn;
	if (!L.bOn) return;
	PP.DepthOfFieldFocalDistance = L.FocusCm;
	PP.DepthOfFieldFstop = L.FStop;
	PP.DepthOfFieldSensorWidth = L.SensorMm;
}
