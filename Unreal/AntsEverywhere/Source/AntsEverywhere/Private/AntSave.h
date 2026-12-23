// Spielstände auf der Festplatte: eine Datei je Kolonie, dazu die vorige Fassung als Sicherung.
// Was in der Datei steht, macht SimCore (antsim/SaveGame.h); wann gespeichert und geladen wird, AAntTerrarium.
#pragma once
#include "CoreMinimal.h"
#include "antsim/SaveGame.h"

/// Eine Momentaufnahme auf dem Weg zur Festplatte (Hintergrund-Aufgabe).
struct FAntSaveJob
{
	AntSim::SaveSnapshot Snap;
	FString Id;
	double SimSeconds = 0.0; // Stand der Kolonie beim Kopieren
	bool bOk = false;        // gilt, sobald die Aufgabe fertig ist

	/// Verdichten und schreiben (nicht im Spiel-Thread).
	void Run();
};

/// Eine gespeicherte Kolonie für das Startmenü.
struct FAntSaveEntry
{
	FString Id;
	FDateTime When; // UTC
	int32 Day = 0, Workers = 0;
	bool bQueenAlive = true, bConnected = false;
	/// "Tag 45, 120 Arbeiterinnen, gespielt am 23.12.2026 14:05" in der eingestellten Sprache.
	FString Label() const;
};

namespace AntSave
{
	/// Ordner der Spielstände. Er liegt beim Benutzer und nicht beim Spiel, damit ein Update nichts löscht.
	FString Folder();
	FString NewId();
	/// Alle lesbaren Spielstände, zuletzt gespielte zuerst.
	TArray<FAntSaveEntry> List();
	/// Datei lesen und an Load geben (Ergebnis: AntSim::SaveError). Ist sie beschädigt, kommt die Sicherung dran.
	int32 Read(const FString& Id, TFunctionRef<int32(const uint8*, int64)> Load);
	/// Ergebnis von AAntTerrarium::LoadColony neben AntSim::SaveError: Die laufende Kolonie ließ sich nicht sichern.
	constexpr int32 CannotKeep = 100;
	/// Meldung zu einem AntSim::SaveError oder CannotKeep.
	FString ErrorText(int32 Code);
}
