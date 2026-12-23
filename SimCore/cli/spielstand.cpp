// antsim spielstand: speichert eine laufende Kolonie, lädt sie in eine frische Welt und prüft, dass beide danach
// bitgleich weiterlaufen. Mit --datei wird stattdessen ein (älterer) Spielstand geladen und eine Weile weitergerechnet.
#include "antsim/SaveGame.h"
#include "antsim/SimWorld.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

using namespace AntSim;

namespace
{
    int fails = 0;
    void Check(const char* what, bool ok) { std::printf("%s %s\n", ok ? "OK    " : "FEHLER", what); if (!ok) fails++; }
    double Ms(std::chrono::steady_clock::time_point t) { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); }

    /// Zählt nach, ob die geladene Welt in sich stimmt.
    bool Sane(SimWorld& w)
    {
        const GridInfo& g = w.Soil.Grid;
        for (int i = 0; i < w.Ants.Ants.Length(); i++)
            if (w.Ants.Ants[i].state != AntState::Unborn && !g.InBounds(w.Ants.Ants[i].cell)) return false;
        return w.Bio.Length() == w.Ants.Ants.Length() && w.Motion.Gait.Length() == w.Ants.Ants.Length();
    }

    struct Loaded { SoilSettings soil; AntSettings ants; MotionSettings motion; SimWorld w; };

    void Print(const SaveInfo& i)
    {
        std::printf("Spielstand: Format %d, Nest %u, Tag %.1f, %d Arbeiterinnen, %d Brut, Königin %s%s\n", i.format, i.seed, i.day, i.workers, i.brood,
                    i.queenAlive ? "lebt" : "tot", i.connected ? ", zwei Terrarien" : "");
    }
}

int SaveCommand(const SoilSettings& soil, const AntSettings& ants, const MotionSettings& motion, uint seed, double hours, const std::string& file, const std::string& out)
{
    if (!file.empty())
    {
        std::ifstream f(file, std::ios::binary);
        std::vector<byte> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        Loaded b;
        SaveInfo info;
        std::string note;
        int e = SaveGame::Load(d.data(), d.size(), b.w, &b.soil, &b.ants, &b.motion, &note);
        if (e == SaveError::None) { SaveGame::ReadInfo(d.data(), d.size(), info); Print(info); }
        if (!note.empty()) std::printf("Unterschiede zur heutigen Version:\n%s", note.c_str());
        Check("Datei lässt sich laden", e == SaveError::None);
        if (e != SaveError::None) return 3;
        Check("Zahl der Arbeiterinnen stimmt", b.w.Ants.Stats[AntStat::Hatched] == info.workers);
        const double day = b.w.Clock.day;
        b.w.Step((int)(hours * 72000.0));
        std::printf("%.2f h später: Tag %.1f, %d Arbeiterinnen\n", hours, b.w.Clock.day, b.w.Ants.Stats[AntStat::Hatched]);
        Check("Kolonie läuft weiter", b.w.Clock.day > day && b.w.Ants.Stats[AntStat::Hatched] > 0 && b.w.Year.QueenAlive() == info.queenAlive && Sane(b.w));
        return fails ? 3 : 0;
    }

    Loaded a;
    a.soil = soil; a.ants = ants; a.motion = motion;
    a.w.Init(&a.soil, &a.ants, seed, &a.motion);
    int left = (int)(hours * 72000.0) + 137; // krumme Zahl: mitten zwischen den Aufgaben, die nur alle n Ticks laufen
    for (; left > 0; left -= 100) a.w.Step(math::min(left, 100));

    SaveSnapshot s;
    auto t = std::chrono::steady_clock::now();
    s.Capture(a.w);
    const double copy = Ms(t);
    s.Info.extra.push_back({"name", "Test = mit Zeichen\nund Umbruch äöü"});
    t = std::chrono::steady_clock::now();
    std::vector<byte> d = s.Pack();
    const double pack = Ms(t);
    if (!out.empty()) { std::ofstream f(out, std::ios::binary); f.write((const char*)d.data(), (std::streamsize)d.size()); }

    SaveInfo info;
    Check("Kopf lesbar aus den ersten 64 KB", SaveGame::ReadInfo(d.data(), math::min((int)d.size(), 65536), info) == SaveError::None);
    Print(info);
    Check("freie Angaben kommen zurück", info.Extra("name") == "Test = mit Zeichen und Umbruch äöü");

    Loaded b;
    std::string note;
    t = std::chrono::steady_clock::now();
    int e = SaveGame::Load(d.data(), d.size(), b.w, &b.soil, &b.ants, &b.motion, &note);
    std::printf("Kopieren %.0f ms (%.0f MB), Verdichten %.0f ms, Datei %.1f MB, Laden %.0f ms\n", copy, s.Bytes() / 1e6, pack, d.size() / 1e6, Ms(t));
    if (!note.empty()) std::printf("%s", note.c_str());
    Check("Laden ohne Fehler und ohne unbekannte Felder", e == SaveError::None && note.empty());
    if (e != SaveError::None) return 3;

    // Gleichschritt: alle Felder vergleichen, zuerst sofort, dann über 10 Minuten Spielzeit
    SaveSnapshot x, y;
    std::string diff;
    const int steps[] = {0, 1, 7, 92, 400, 1500, 4000, 6000};
    int ticks = 0;
    for (int n : steps)
    {
        a.w.Step(n); b.w.Step(n); ticks += n;
        x.Capture(a.w); y.Capture(b.w);
        diff = x.Difference(y);
        if (!diff.empty()) break;
    }
    if (!diff.empty()) std::printf("Unterschied nach %d Ticks: %s\n", ticks, diff.c_str());
    Check("geladene Kolonie läuft bitgleich weiter (10 min)", diff.empty());

    // Beschädigte Dateien werden abgelehnt, ohne abzustürzen
    int bad = 0, tries = 0;
    for (size_t k = 9; k < d.size(); k += d.size() / 23, tries++)
    {
        std::vector<byte> c = d; c[k] ^= 0x20;
        Loaded z; bad += SaveGame::Load(c.data(), c.size(), z.w, &z.soil, &z.ants, &z.motion) != SaveError::None;
        c = d; c.resize(k); tries++;
        Loaded q; bad += SaveGame::Load(c.data(), c.size(), q.w, &q.soil, &q.ants, &q.motion) != SaveError::None;
    }
    Check("beschädigte und abgeschnittene Dateien werden abgelehnt", bad == tries);
    return fails ? 3 : 0;
}
