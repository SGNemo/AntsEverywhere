// Spielstand: die ganze Kolonie speichern und genauso weiterlaufen lassen.
//
// - Gespeichert wird jedes Feld ab SimWorld mit seinem NAMEN (src/SaveFields.inl, erzeugt von tools/gen_save.py).
//   Neue Felder brauchen keinen eigenen Code: Fehlt eines in einem älteren Spielstand, behält es den Wert aus Init.
//   Felder, die es nicht mehr gibt, werden übergangen. Einen Namen also nur ändern, wenn der alte Wert wegfallen darf.
// - Von den Einstellungen kommen nur die in den Spielstand, die vom Standard abweichen, dazu Größe und Form des
//   Terrariums. Nach einem Update gelten so die neuen Verhaltenswerte auch für alte Kolonien.
// - Drei Schritte, damit das Spiel nicht hängt: Capture (Kopie, wenige ms, die Welt muss stehen), Pack (verdichten, darf
//   auf einem anderen Thread neben der laufenden Simulation laufen), die Datei schreibt der Aufrufer.
// Prüfen: antsim spielstand (siehe README).
#pragma once
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include "antsim/Api.h"
#include "antsim/umath.h"
#include "antsim/SoilSettings.h"
#include "antsim/AntSettings.h"
#include "antsim/MotionSettings.h"

namespace AntSim
{
    class SimWorld;

    /// Was im Kopf der Datei steht (schnell lesbar, für das Menü).
    struct SaveInfo
    {
        static constexpr int Format = 1; // erhöhen, wenn sich der Aufbau der Datei ändert (nicht bei neuen Feldern)
        int format = 0;
        uint seed = 0;
        double day = 0.0;     // Alter der Kolonie in Kolonietagen
        int workers = 0;
        int brood = 0;        // Eier, Larven und Puppen
        bool queenAlive = true;
        bool connected = false;
        /// Freie Angaben des Spiels (Name, Zeitpunkt, Kamera ...), Schlüssel ohne "=" und Zeilenumbruch.
        std::vector<std::pair<std::string, std::string>> extra;
        /// Gespeicherte Einstellungen (soil.sizeX ...).
        std::vector<std::pair<std::string, std::string>> settings;

        std::string Extra(const std::string& key, const std::string& other = "") const
        {
            for (const auto& e : extra) if (e.first == key) return e.second;
            return other;
        }
    };

    /// Ergebnis von ReadInfo und Load (das Spiel macht daraus einen Text in seiner Sprache).
    struct SaveError
    {
        static constexpr int None = 0;
        static constexpr int NotASave = 1;  // keine Spielstand-Datei
        static constexpr int Damaged = 2;   // unvollständig oder verändert
        static constexpr int TooNew = 3;    // von einer neueren Version des Spiels
        static constexpr int NoFit = 4;     // passt nicht zum Terrarium, das diese Version baut
    };

    struct SaveData;

    /// Momentaufnahme einer Welt.
    class ANTSIM_API SaveSnapshot
    {
    public:
        SaveSnapshot();
        ~SaveSnapshot();
        SaveSnapshot(const SaveSnapshot&) = delete;
        SaveSnapshot& operator=(const SaveSnapshot&) = delete;

        /// Kopiert den Zustand. Kein Tick darf gleichzeitig laufen.
        void Capture(SimWorld& w);
        /// Fertige Datei. Rührt die Welt nicht an.
        std::vector<byte> Pack() const;
        /// Felder, die sich von o unterscheiden, "" = alles bitgleich (Prüfung).
        std::string Difference(const SaveSnapshot& o) const;
        /// Felder mit ungültigen Kommazahlen (NaN oder unendlich), "" = keine (Prüfung).
        std::string Invalid() const;
        /// Größe der Kopie im Speicher (Bytes).
        size_t Bytes() const;

        SaveInfo Info; // extra darf der Aufrufer vor Pack ergänzen
    private:
        std::unique_ptr<SaveData> data;
    };

    struct ANTSIM_API SaveGame
    {
        /// Nur den Kopf lesen (size darf auch nur der Anfang der Datei sein, 64 KB reichen immer). Ergebnis: SaveError.
        static int ReadInfo(const byte* file, size_t size, SaveInfo& info);
        /// Baut die Welt aus der Datei auf. Die drei Einstellungen kommen mit Standardwerten herein, bekommen die
        /// gespeicherten Werte und müssen leben, solange die Welt läuft (wie bei SimWorld::Init).
        /// Ergebnis: SaveError; bei einem Fehler ist die Welt leer. note (optional, fürs Protokoll): Felder, die der
        /// Spielstand nicht hatte oder die es nicht mehr gibt.
        static int Load(const byte* file, size_t size, SimWorld& w, SoilSettings* soil, AntSettings* ants, MotionSettings* motion,
                        std::string* note = nullptr);
    };
}
