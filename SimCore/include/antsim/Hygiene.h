// Hygiene und Krankheit (Paket K, Studien-Dokument "Hygiene, Abfall und Krankheit").
//
// - Toiletten: Wer genug verdaut hat, geht zur nächsten Toilette. Die erste Ameise ohne Toilette in der Nähe wählt
//   eine Ecke einer Kammer. Höchstens toiletMax je Nest (Czaczkes 2015: 1–4 Kotflecken in Kammerecken).
// - Tote: 15 % der frischen und 80 % der 1–6 Tage alten Leichen werden als tot erkannt (Diez 2013). Das Tragen selbst
//   macht AntJobs (CorpseCarry), hier steht nur, welche Leiche schon "riecht".
// - Abfall (Futterreste, leere Kokons, vernichtete Brut) wird auf den Abfallhaufen draußen getragen.
// - Futterreste und Leichen schimmeln nach 3–5 feuchten Tagen und geben Sporen ab. Sporen wandern bei Kontakt weiter,
//   Putzen halbiert sie, hohe Last verkürzt das Leben. Kranke Brut wird vernichtet.
//
// Zerfall, Schimmel und Sterben rechnen in Kolonietagen (Clock.dayStep), Kontakte und Putzen in Sekunden.
#pragma once
#include <vector>
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/Native.h"
#include "antsim/SimTypes.h"
#include "antsim/AntOrders.h"
#include "antsim/HygieneSettings.h"

namespace AntSim
{
    class SimWorld;

    /// Ein Stück Abfall.
    struct WasteItem
    {
        static constexpr byte None = 0;
        static constexpr byte Food = 1;     // Futterrest (kann schimmeln)
        static constexpr byte Cocoon = 2;   // leere Puppenhülle
        static constexpr byte DeadBrood = 3; // vernichtete kranke Brut
        int3 cell;
        byte kind = 0;          // None = Platz frei
        byte onMidden = 0;      // 1 = liegt auf dem Abfallhaufen
        float ageDays = 0.0f;
        float size = 0.0f;      // ungefähre Größe in mm
        float mold = 0.0f;      // 0 = frisch, 1 = ganz verschimmelt
        float wetDays = 0.0f;   // Tage in feuchter Umgebung
        int carrier = 0;        // Ameise, die es trägt (0 = liegt)
    };

    struct Toilet
    {
        int3 cell;
        int uses = 0;           // 0 = Platz frei
        int walls = 0;          // so viele der 8 waagerechten Nachbarn waren Wand (Ecke ab 3)
        float foundDay = 0.0f;
        float crowded = 0.0f;   // Kolonietage, seit denen Brut daneben liegt (dann wird sie aufgegeben)
    };

    struct HygieneStat
    {
        static constexpr int Toilets = 0;
        static constexpr int ToiletVisits = 1;
        static constexpr int WasteInside = 2;
        static constexpr int WasteMidden = 3;
        static constexpr int WasteMade = 4;
        static constexpr int WasteOut = 5;     // so oft hinausgetragen
        static constexpr int Moldy = 6;        // schimmelnde Stücke im Nest (auch Leichen)
        static constexpr int SporePermille = 7; // mittlere Sporenlast der Arbeiterinnen × 1000
        static constexpr int SporeMaxPermille = 8;
        static constexpr int Contacts = 9;
        static constexpr int SelfGrooms = 10;
        static constexpr int SocialGrooms = 11;
        static constexpr int SporeDeaths = 12;
        static constexpr int BroodKilled = 13;
        static constexpr int KeptOut = 14;
        static constexpr int BroodCleaned = 15;  // belastete Brut geputzt
        static constexpr int MixedContacts = 16; // Begegnungen zwischen einer Sammlerin und einem Tier des Innendienstes
        static constexpr int ForagerContacts = 17; // Begegnungen zweier Sammlerinnen
        static constexpr int Faded = 18;          // Sterbende, die sich zurückzogen und jetzt tot sind
        static constexpr int FadedOutside = 19;   // davon draußen gestorben
        static constexpr int SickPermille = 20;   // "Krankheit gerochen", Mittel der Arbeiterinnen × 1000
        static constexpr int BroodDeepened = 21;  // Brut tiefer gelegt, weil es nach Pilz riecht
        static constexpr int LongGrooms = 22;     // gegenseitiges Putzen über 2 min
        static constexpr int Count = 23;
    };

    class ANTSIM_API Hygiene
    {
    public:
        static constexpr int MaxWaste = 256;
        static constexpr int MaxToilets = 8;
        static constexpr int MaxSpots = 256;
        NativeArray<WasteItem> Waste;
        NativeArray<Toilet> Toilets;
        /// Kotflecken fürs Zeichnen: xyz = Zelle (Kammerboden), w = Menge (Zahl der Besuche dort).
        NativeArray<float4> Spots;
        /// Sporenlast je Brutstück (Arbeiterinnen: Bio[i].spores).
        NativeArray<float> BroodSpores;
        /// Darmfüllung je Ameise, ab 1 muss sie.
        NativeArray<float> Gut;
        NativeArray<ushort> DistToilet;
        /// Krankheit gerochen je Ameise, 0..1 (Begegnungen mit Belasteten).
        NativeArray<float> Sick;
        NativeArray<int> Stats;
        /// Abfallhaufen ohne Leichen (Mitte, Zahl der Stücke); leer: die Abfallecke der Umgebung.
        float4 Pile;

        void Init(SimWorld& w);
        void ScheduleTick(SimWorld& w, float tickSeconds);
        /// Raster wurde größer (zweites Terrarium): Felder umziehen.
        void Regrid(const GridInfo& from, const GridInfo& to);
        void Dispose();

        /// Abfall anlegen (z. B. Reste von Beute). Rückgabe: Nummer oder -1, wenn kein Platz ist.
        int AddWaste(int3 cell, byte kind, float sizeMm);
        /// Eingriff des Halters: Abfallhaufen wegräumen (Leichen und Abfall draußen).
        void ClearMidden(SimWorld& w);
        /// Halter-Eingriff und Test: eine Ameise mit Sporen belasten.
        void Contaminate(SimWorld& w, int ant, float load);
        /// Wird diese Leiche schon als tot erkannt? days = Tage seit dem Tod. Fest je Leiche.
        static bool CorpseNoticed(const HygieneSettings& s, const Corpse& c, int index, float days);
        /// Gehört sie zu den wenigen, die gern Leichen tragen? Fest je Tier.
        static bool CarriesDead(const HygieneSettings& s, const Ant& a) { return (float)((math::asuint(a.threshold) >> 7) % 1000u) < 1000.0f * s.corpseCarriers; }
        /// Arbeiterin stirbt an Sporen oder im Kampf; Brut oder Leiche in den Kiefern bleibt liegen. false = trägt Erde, später noch einmal.
        static bool KillAnt(SimWorld& w, int i);

    private:
        friend struct SaveAccess; // Spielstand (SaveGame.cpp)
        AntGrid nearby;
        std::vector<int> meetBest;     // je Ameise: nächste Nachbarin beim Beginn einer Begegnung (Contacts, vorab parallel)
        std::vector<int> toiletQueue, reachQueue;
        NativeArray<ushort> reach; // Wege ab der Gründerin einer neuen Toilette
        NativeArray<byte> prevMode, prevRole, prevStage;
        NativeArray<int> prevPartner;
        NativeArray<float> prevCrop;
        std::vector<byte> lingered;    // je Ameise: ist auf diesem Gang schon draußen geblieben
        std::vector<float> groomFor;   // je Ameise: s, die sie schon geputzt wird
        int prevFeeds = 0;
        int wasteRequests = 0;
        Random rng;

        void Contacts(SimWorld& w);
        void Second(SimWorld& w, const OrderWalker& walk, float sec);
        void UpdateToilets(SimWorld& w, const OrderWalker& walk);
        bool FoundToilet(SimWorld& w, const OrderWalker& walk, int ant);
        void SeekCorpses(SimWorld& w, const OrderWalker& walk, float sec);
        void UpdateDying(SimWorld& w, const OrderWalker& walk);
        void DeepenBrood(SimWorld& w, const OrderWalker& walk, float sec);
        void SmellSick(SimWorld& w, int i, int from);
        void UpdateWaste(SimWorld& w, const OrderWalker& walk, float sec, float days);
        void UpdateSpores(SimWorld& w, const OrderWalker& walk, float sec, float days);
        void Share(float& a, float& b, float part) { float d = (a - b) * part; a -= d; b += d; }
    };
}
