#include "AntSave.h"
#include "AntLang.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"

DEFINE_LOG_CATEGORY_STATIC(LogAntSave, Log, All);

namespace
{
	const TCHAR* const FileEnd = TEXT(".antsave");
	const TCHAR* const BackupEnd = TEXT(".sicherung");

	FString MainPath(const FString& Id) { return AntSave::Folder() / (Id + FileEnd); }
	FString BackupPath(const FString& Id) { return AntSave::Folder() / (Id + BackupEnd); }

	/// Nur den Anfang der Datei lesen: dort steht alles fürs Menü.
	bool ReadHead(const FString& Path, AntSim::SaveInfo& Info)
	{
		TUniquePtr<FArchive> Ar(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
		if (!Ar) return false;
		TArray<uint8> Head;
		Head.SetNumUninitialized((int32)FMath::Min<int64>(Ar->TotalSize(), 65536));
		Ar->Serialize(Head.GetData(), Head.Num());
		return !Ar->IsError() && AntSim::SaveGame::ReadInfo(Head.GetData(), (size_t)Head.Num(), Info) == AntSim::SaveError::None;
	}
}

void FAntSaveJob::Run()
{
	const std::vector<AntSim::byte> Data = Snap.Pack();
	IFileManager& Files = IFileManager::Get();
	const FString Path = MainPath(Id), Temp = Path + TEXT(".neu");
	Files.MakeDirectory(*AntSave::Folder(), true);
	// Erst vollständig daneben schreiben, dann tauschen: Ein Absturz mittendrin lässt immer einen ganzen Spielstand übrig
	const TArrayView<const uint8> View(Data.data(), (int32)Data.size());
	bOk = FFileHelper::SaveArrayToFile(View, *Temp);
	if (!bOk) Files.Delete(*Temp, false, true, true); // Platte voll: das halbe Stück nicht auch noch liegen lassen
	if (bOk && Files.FileExists(*Path)) bOk = Files.Move(*BackupPath(Id), *Path, true);
	if (bOk) bOk = Files.Move(*Path, *Temp, true);
	if (!bOk) { UE_LOG(LogAntSave, Error, TEXT("Spielstand nicht geschrieben: %s"), *Path); }
}

FString FAntSaveEntry::Label() const
{
	const FDateTime Local = When + (FDateTime::Now() - FDateTime::UtcNow());
	const FString Date = Local.ToString(AE_STR("%d.%m.%Y %H:%M", "%Y-%m-%d %H:%M"));
	if (!bQueenAlive && Workers == 0) return AE_FMT("Tag %d, ausgestorben, gespielt am %s", "Day %d, died out, played %s", Day, *Date);
	return Workers == 1 ? AE_FMT("Tag %d, 1 Arbeiterin, gespielt am %s", "Day %d, 1 worker, played %s", Day, *Date)
	                    : AE_FMT("Tag %d, %d Arbeiterinnen, gespielt am %s", "Day %d, %d workers, played %s", Day, Workers, *Date);
}

FString AntSave::Folder() { return FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("AntsEverywhere"), TEXT("Kolonien")); }

FString AntSave::NewId()
{
	return FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S-")) + FGuid::NewGuid().ToString().Left(4);
}

TArray<FAntSaveEntry> AntSave::List()
{
	IFileManager& Files = IFileManager::Get();
	TArray<FString> Found, Backups;
	Files.FindFiles(Found, *(Folder() / (FString(TEXT("*")) + FileEnd)), true, false);
	Files.FindFiles(Backups, *(Folder() / (FString(TEXT("*")) + BackupEnd)), true, false);
	Found.Append(Backups);
	TSet<FString> Ids;
	for (const FString& F : Found) Ids.Add(FPaths::GetBaseFilename(F));

	TArray<FAntSaveEntry> Out;
	for (const FString& Id : Ids)
	{
		AntSim::SaveInfo Info;
		if (!ReadHead(MainPath(Id), Info) && !ReadHead(BackupPath(Id), Info))
		{
			UE_LOG(LogAntSave, Warning, TEXT("Spielstand %s ist nicht lesbar"), *Id);
			continue;
		}
		FAntSaveEntry E;
		E.Id = Id;
		E.When = FDateTime(FCString::Atoi64(UTF8_TO_TCHAR(Info.Extra("zeit", "0").c_str())));
		E.Day = FMath::FloorToInt(Info.day) + 1;
		E.Workers = Info.workers;
		E.bQueenAlive = Info.queenAlive;
		E.bConnected = Info.connected;
		Out.Add(E);
	}
	Out.Sort([](const FAntSaveEntry& A, const FAntSaveEntry& B) { return A.When > B.When; });
	return Out;
}

int32 AntSave::Read(const FString& Id, TFunctionRef<int32(const uint8*, int64)> Load)
{
	int32 First = AntSim::SaveError::NotASave;
	TArray<uint8> Data;
	const FString Path = MainPath(Id);
	const bool bMain = FFileHelper::LoadFileToArray(Data, *Path, FILEREAD_Silent);
	if (bMain)
	{
		First = Load(Data.GetData(), Data.Num());
		if (First != AntSim::SaveError::Damaged && First != AntSim::SaveError::NotASave) return First;
		UE_LOG(LogAntSave, Warning, TEXT("Spielstand beschädigt, nehme die Sicherung: %s"), *Path);
	}
	Data.Reset();
	if (!FFileHelper::LoadFileToArray(Data, *BackupPath(Id), FILEREAD_Silent)) return First;
	const int32 Second = Load(Data.GetData(), Data.Num());
	// Die beschädigte Datei beiseitelegen, sonst verdrängt sie beim nächsten Speichern die gute Sicherung
	if (Second == AntSim::SaveError::None && bMain) IFileManager::Get().Move(*(Path + TEXT(".defekt")), *Path, true);
	return Second;
}

FString AntSave::ErrorText(int32 Code)
{
	switch (Code)
	{
		case AntSim::SaveError::None: return FString();
		case AntSim::SaveError::TooNew: return AE_STR("Dieser Spielstand stammt aus einer neueren Version des Spiels.", "This save was made with a newer version of the game.");
		case AntSim::SaveError::NoFit: return AE_STR("Dieser Spielstand passt nicht mehr zu dieser Version des Spiels.", "This save no longer fits this version of the game.");
		case AntSave::CannotKeep: return AE_STR("Die laufende Kolonie ließ sich nicht speichern, darum wurde nichts geladen. Ist die Festplatte voll?", "The running colony could not be saved, so nothing was loaded. Is the disk full?");
		default: return AE_STR("Dieser Spielstand ist beschädigt und lässt sich nicht laden.", "This save is damaged and cannot be loaded.");
	}
}
