#include "AntSound.h"
#include "AntIntro.h"
#include "AntTerrarium.h"
#include "SimSpace.h"
#include "Ton/Core/TonRegie.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundWave.h"
#include "antsim/SimWorld.h"

DEFINE_LOG_CATEGORY_STATIC(LogAntSound, Log, All);

struct FAntSoundState
{
	AntTon::Regie Regie;
	AntTon::Out Out;
};

namespace
{
	constexpr int32 NumVolumes = (int32)EAntVolume::Anzahl;
	const TCHAR* const VolumeSection = TEXT("AntsEverywhere.Ton");
	const TCHAR* const VolumeKeys[NumVolumes] = { TEXT("Gesamt"), TEXT("Geraeusche"), TEXT("Musik") };
	constexpr float VolumeDefaults[NumVolumes] = { 0.8f, 0.8f, 0.7f };
	float GAntVolumes[NumVolumes] = { 0.8f, 0.8f, 0.7f };
	bool GAntVolumesChanged = false;
	TWeakObjectPtr<UAntSound> GAntSound;

	/// Regler (0..1) in Verstärkung: das Gehör empfindet doppelt so laut etwa bei zehn dB mehr
	float Curve(float V) { return V * V; }
	float SoundGain() { return Curve(GAntVolumes[0]) * Curve(GAntVolumes[1]); }
	float MusicGainNow() { return Curve(GAntVolumes[0]) * Curve(GAntVolumes[2]) * AntTon::MusicGain; }

	int32 ShotIndex(int32 Shot, int32 Variant)
	{
		int32 I = AntTon::LoopCount;
		for (int32 s = 0; s < Shot; s++) I += AntTon::ShotVariants[s];
		return I + FMath::Clamp(Variant, 0, AntTon::ShotVariants[Shot] - 1);
	}
	int32 MusicIndex(int32 M) { return ShotIndex(AntTon::ShotCount - 1, 0) + AntTon::ShotVariants[AntTon::ShotCount - 1] + M; }

	void SaveVolumes()
	{
		if (!GAntVolumesChanged || !GConfig) return;
		GAntVolumesChanged = false;
		for (int32 i = 0; i < NumVolumes; i++) GConfig->SetFloat(VolumeSection, VolumeKeys[i], GAntVolumes[i], GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

UAntSound* UAntSound::Get() { return GAntSound.Get(); }

float UAntSound::Volume(EAntVolume Which) { return GAntVolumes[FMath::Clamp((int32)Which, 0, NumVolumes - 1)]; }

void UAntSound::SetVolume(EAntVolume Which, float Value)
{
	GAntVolumes[FMath::Clamp((int32)Which, 0, NumVolumes - 1)] = FMath::Clamp(Value, 0.f, 1.f);
	GAntVolumesChanged = true;
}

void UAntSound::ResetVolumes()
{
	for (int32 i = 0; i < NumVolumes; i++) GAntVolumes[i] = VolumeDefaults[i];
	GAntVolumesChanged = true;
}

void UAntSound::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	State = new FAntSoundState();
	GAntSound = this;
	if (GConfig)
		for (int32 i = 0; i < NumVolumes; i++)
		{
			float V = VolumeDefaults[i];
			GConfig->GetFloat(VolumeSection, VolumeKeys[i], V, GGameUserSettingsIni);
			GAntVolumes[i] = FMath::Clamp(V, 0.f, 1.f);
		}
}

void UAntSound::Deinitialize()
{
	SaveVolumes();
	if (GAntSound.Get() == this) GAntSound.Reset();
	delete State;
	State = nullptr;
	Super::Deinitialize();
}

void UAntSound::LoadSounds()
{
	bLoaded = true;
	Missing = 0;
	auto Load = [this](const FString& Name, bool bLoop)
	{
		const FString Path = FString::Printf(TEXT("/Game/AntsEverywhere/Ton/%s.%s"), *Name, *Name);
		USoundWave* W = LoadObject<USoundWave>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (W)
		{
			W->bLooping = bLoop;
			// leise gestellt weiterlaufen lassen, sonst bricht Unreal stumme Klänge ab (Musik begänne nach dem Aufdrehen nicht mehr)
			W->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
		}
		else Missing++;
		Waves.Add(W);
	};
	for (int32 i = 0; i < AntTon::LoopCount; i++) Load(FString(ANSI_TO_TCHAR(AntTon::LoopNames[i])), true);
	for (int32 i = 0; i < AntTon::ShotCount; i++)
		for (int32 v = 0; v < AntTon::ShotVariants[i]; v++)
		{
			FString Name(ANSI_TO_TCHAR(AntTon::ShotNames[i]));
			if (AntTon::ShotVariants[i] > 1) Name += FString::Printf(TEXT("_%d"), v + 1);
			Load(Name, false);
		}
	for (int32 i = 0; i < AntTon::MusicCount; i++) Load(FString(ANSI_TO_TCHAR(AntTon::MusicNames[i])), false);
	if (Missing > 0) { UE_LOG(LogAntSound, Warning, TEXT("%d Klänge fehlen in /Game/AntsEverywhere/Ton (Menü AntsEverywhere: Szene neu aufbauen)"), Missing); }

	for (int32 i = 0; i < AntTon::LoopCount; i++) Loops.Add(MakeVoice(AntTon::Placed((AntTon::Loop)i)));
	for (int32 i = 0; i < 14; i++) Voices.Add(MakeVoice(true));
	for (int32 i = 0; i < 6; i++) FlatVoices.Add(MakeVoice(false));
	Music = MakeVoice(false);
}

UAudioComponent* UAntSound::MakeVoice(bool bPlaced)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;
	UAudioComponent* A = NewObject<UAudioComponent>(W->GetWorldSettings(), NAME_None, RF_Transient);
	A->bAutoActivate = false;
	A->bAutoDestroy = false;
	A->bAllowSpatialization = bPlaced;
	// Lautstärke nach Entfernung rechnet die Tonregie (Terrarium in cm, die Unreal-Vorgaben sind für Meter); Unreal legt nur links/rechts fest
	A->bOverrideAttenuation = true;
	A->AttenuationOverrides.bAttenuate = false;
	A->AttenuationOverrides.bSpatialize = bPlaced;
	A->RegisterComponentWithWorld(W);
	return A;
}

void UAntSound::Action(const FString& Name, float Value)
{
	UAntSound* S = Get();
	if (!S) return;
	if (!S->bLoaded) S->LoadSounds();
	std::vector<AntTon::Play> List;
	AntTon::Regie::Keeper(TCHAR_TO_ANSI(*Name.ToLower()), Value, List);
	for (const AntTon::Play& P : List)
	{
		UAudioComponent* A = S->FlatVoices[S->NextFlat];
		S->NextFlat = (S->NextFlat + 1) % S->FlatVoices.Num();
		USoundWave* W = S->Waves[ShotIndex(P.shot, P.variant)];
		const float Gain = P.gain * SoundGain();
		if (!A || !W || Gain < 0.0005f) continue;
		A->Stop();
		A->SetSound(W);
		A->SetVolumeMultiplier(Gain);
		A->SetPitchMultiplier(P.pitch);
		A->Play();
	}
}

bool UAntSound::PlayByName(const FString& Name)
{
	if (!bLoaded) LoadSounds();
	for (const TObjectPtr<USoundWave>& W : Waves)
	{
		if (!W || !W->GetName().Equals(Name, ESearchCase::IgnoreCase)) continue;
		UAudioComponent* A = FlatVoices[NextFlat];
		NextFlat = (NextFlat + 1) % FlatVoices.Num();
		if (!A) return false;
		A->Stop();
		A->SetSound(W);
		A->SetVolumeMultiplier(FMath::Max(0.1f, Curve(GAntVolumes[0])));
		A->SetPitchMultiplier(1.f);
		A->Play();
		return true;
	}
	return false;
}

FString UAntSound::Status() const
{
	FString S = FString::Printf(TEXT("Gesamt %.0f %%, Geräusche %.0f %%, Musik %.0f %%"), GAntVolumes[0] * 100.f, GAntVolumes[1] * 100.f, GAntVolumes[2] * 100.f);
	if (!State || !bLoaded) return S + TEXT("\nnoch nichts geladen");
	S += FString::Printf(TEXT("\nfehlende Klänge: %d, Musik: %s"), Missing, MusicNow >= 0 ? ANSI_TO_TCHAR(AntTon::MusicNames[MusicNow]) : TEXT("Stille"));
	for (int32 i = 0; i < AntTon::LoopCount; i++)
		if (State->Out.loop[i] > 0.f)
			S += FString::Printf(TEXT("\n%s %.3f"), ANSI_TO_TCHAR(AntTon::LoopNames[i]), State->Out.loop[i]);
	return S;
}

void UAntSound::SimChanged()
{
	if (State) State->Regie.Reset();
}

void UAntSound::Observe(const AntSim::SimWorld& World, const AAntTerrarium& Terrarium, float DeltaSeconds)
{
	UWorld* W = GetWorld();
	if (!State || !W || DeltaSeconds <= 0.f) return;
	if (!bLoaded) LoadSounds();

	// gemerkte Regler nicht bei jedem Ruck am Schieber schreiben
	SaveTimer -= DeltaSeconds;
	if (SaveTimer <= 0.f) { SaveVolumes(); SaveTimer = 2.f; }

	const FTransform& Tr = Terrarium.GetActorTransform();
	AntTon::Input In;
	In.world = &World;
	In.dt = FMath::Min(DeltaSeconds, 0.1f);
	In.tempo = Terrarium.TimeScale;
	In.paused = Terrarium.bPaused;
	if (const APlayerController* PC = W->GetFirstPlayerController())
		if (PC->PlayerCameraManager)
			In.camera = SimSpace::ToSim(Tr.InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()));
	if (const AAntIntro* I = AAntIntro::Get(W, false))
		switch (I->Phase())
		{
			case EAntIntroPhase::Menu:
			case EAntIntroPhase::Loading: In.stage = AntTon::Stage::Menu; break;
			case EAntIntroPhase::Film: In.stage = AntTon::Stage::Film; In.filmTime = I->FilmSeconds(); break;
			case EAntIntroPhase::Tube:
			case EAntIntroPhase::Moving: In.stage = AntTon::Stage::Tube; break;
			default: break;
		}

	const bool bMusic = NextMusic >= 0 || (Music && Music->IsPlaying());
	if (!bMusic) MusicNow = -1;
	AntTon::Out& Out = State->Out;
	State->Regie.Update(In, bMusic, Out);
	const float Gain = SoundGain();

	for (int32 i = 0; i < AntTon::LoopCount; i++)
	{
		UAudioComponent* A = Loops[i];
		if (!A || !Waves[i]) continue;
		const float V = Out.loop[i] * Gain;
		if (V < 0.0003f)
		{
			if (A->IsPlaying()) A->Stop();
			continue;
		}
		A->SetVolumeMultiplier(V);
		A->SetPitchMultiplier(Out.loopPitch[i]);
		if (AntTon::Placed((AntTon::Loop)i)) A->SetWorldLocation(Tr.TransformPosition(SimSpace::ToUE(Out.loopAt[i])));
		if (!A->IsPlaying())
		{
			A->SetSound(Waves[i]);
			A->Play();
		}
	}

	for (const AntTon::Play& P : Out.shots)
	{
		UAudioComponent* A = Voices[NextVoice];
		NextVoice = (NextVoice + 1) % Voices.Num();
		USoundWave* Wave = Waves[ShotIndex(P.shot, P.variant)];
		if (!A || !Wave || P.gain * Gain < 0.0005f) continue;
		A->Stop();
		A->SetSound(Wave);
		A->SetWorldLocation(Tr.TransformPosition(SimSpace::ToUE(P.at)));
		A->SetVolumeMultiplier(P.gain * Gain);
		A->SetPitchMultiplier(P.pitch);
		A->Play();
	}

	// Musik: ein Stück nach dem anderen; ein laufendes wird erst ausgeblendet
	if (!Music) return;
	if (Out.startMusic >= 0)
	{
		NextMusic = Out.startMusic;
		NextMusicFrom = Out.musicFrom;
		MusicFadeOut = 1.f;
	}
	else if (Out.stopMusic > 0.f) MusicFadeOut = Out.stopMusic;
	if (MusicFadeOut > 0.f && Music->IsPlaying())
	{
		MusicFade -= DeltaSeconds / MusicFadeOut;
		if (MusicFade <= 0.f) Music->Stop();
	}
	else MusicFade = FMath::Min(1.f, MusicFade + DeltaSeconds / 0.5f);
	if (!Music->IsPlaying())
	{
		MusicFadeOut = 0.f;
		if (NextMusic >= 0)
		{
			MusicNow = NextMusic;
			NextMusic = -1;
			MusicFade = NextMusicFrom > 0.5f ? 0.f : 1.f;
			if (USoundWave* Wave = Waves[MusicIndex(MusicNow)])
			{
				Music->SetSound(Wave);
				Music->SetVolumeMultiplier(MusicFade * MusicGainNow());
				Music->Play(NextMusicFrom);
			}
		}
	}
	Music->SetVolumeMultiplier(FMath::Max(0.f, MusicFade) * MusicGainNow());
}
