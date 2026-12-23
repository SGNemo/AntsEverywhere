// Ton des Spiels: spielt ab, was die Tonregie (Private/Ton/Core/TonRegie, ohne Unreal) aus der Simulation heraushört, dazu
// Klänge der Eingriffe und die Musik. Klänge liegen in Rohdaten/Ton (erzeugt von Tools/TonLab) und werden von
// Content/Python/ae_ton.py nach /Game/AntsEverywhere/Ton importiert. Fehlen sie, bleibt das Spiel einfach still.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AntSound.generated.h"

class AAntTerrarium;
class UAudioComponent;
class USoundWave;
struct FAntSoundState;
namespace AntSim { class SimWorld; }

/// Lautstärke-Regler (Einstellungen, Reiter "Ton").
enum class EAntVolume : uint8 { Gesamt, Geraeusche, Musik, Anzahl };

UCLASS()
class ANTSEVERYWHERE_API UAntSound : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
	{
		return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
	}

	/// Der Ton des laufenden Spiels (nullptr = keins).
	static UAntSound* Get();

	/// Regler 0..1; gelten sofort und werden gemerkt.
	static float Volume(EAntVolume Which);
	static void SetVolume(EAntVolume Which, float Value);
	static void ResetVolumes();

	/// Leises Tippen für Knöpfe.
	static void Click() { Action(TEXT("tippen")); }
	/// Klang zu einem Eingriff (Namen wie UAntHabitatComponent::Keeper, dazu giessen, anstecken, tippen); andere Namen bleiben still.
	static void Action(const FString& Name, float Value = 1.f);
	/// Einen Klang direkt abspielen, zum Anhören (Konsole: ant.ton <Name>). false = gibt es nicht.
	bool PlayByName(const FString& Name);
	/// Was gerade zu hören ist (Konsole: ant.ton).
	FString Status() const;

	/// Einmal pro Bild vom Terrarium gerufen, solange die Simulation steht.
	void Observe(const AntSim::SimWorld& World, const AAntTerrarium& Terrarium, float DeltaSeconds);
	/// Neustart oder zweites Terrarium: die Ameisen von vorher vergessen.
	void SimChanged();

private:
	void LoadSounds();
	UAudioComponent* MakeVoice(bool bPlaced);
	UPROPERTY() TArray<TObjectPtr<USoundWave>> Waves;          // Schleifen, Einzelklänge, Musik hintereinander
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Loops;     // je Schleife einer
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices;    // Einzelklänge mit Ort, reihum
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> FlatVoices; // Einzelklänge ohne Ort
	UPROPERTY() TObjectPtr<UAudioComponent> Music;
	FAntSoundState* State = nullptr; // Tonregie (ohne Unreal-Typen im Kopf)
	int32 NextVoice = 0, NextFlat = 0, Missing = 0;
	bool bLoaded = false;
	/// Musik: Ein- und Ausblenden, danach folgt NextMusic
	float MusicFade = 0.f, MusicFadeOut = 0.f, NextMusicFrom = 0.f;
	int32 NextMusic = -1, MusicNow = -1;
	float SaveTimer = 0.f;
};
