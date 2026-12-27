// antvis: Ameisen-Darstellung ohne Unreal prüfen.
//   antvis studio OUT            Musterstücke nebeneinander (Arbeiterin, Jungtier, voller Kropf, mit Krümel/Kokon,
//                                Königin, mittlere/ferne Form, Brut, Honig) → OUT/scene.json + scene.bin
//   antvis colony OUT [--minutes M] [--seed S] [--ants N]
//                                echte Kolonie (Sim-Kern) M Minuten, dann 3 s Bewegung; Sand-Oberfläche um die
//                                dichteste Stelle an der vorderen Scheibe, Kamera davor
//   antvis wischer [--ants N]    Findet jede laufende Ameise ihre Lage im letzten Bild (Bewegungsvektoren)?
//   antvis bench [--ants N]      Zeit für Detail-Auswahl + BuildFrame bei N Ameisen
//   antvis stats                 Dreiecke/Ecken je Form
// Bilder: node web/render.mjs OUT (three.js im Chromium, Material wie das Unreal-Material nachgebaut).
#include "AntMeshKit.h"
#include "AntPose.h"
#include "AntRideCam.h"
#include "antsim/SimWorld.h"
#include "antsim/AntRig.h"
#include "antsim/AntMotion.h"
#include "antsim/SurfaceNetsJob.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <functional>
#include <filesystem>

using namespace AntVis;
using AntSim::float3;
using AntSim::float4;
using AntSim::int3;
namespace m = AntSim::math;

namespace
{
    struct Writer
    {
        std::vector<char> bin;
        std::string json;
        template <class T> size_t Put(const std::vector<T>& v)
        {
            while (bin.size() % 4) bin.push_back(0);
            size_t off = bin.size();
            const char* p = (const char*)v.data();
            bin.insert(bin.end(), p, p + v.size() * sizeof(T));
            return off;
        }
    };

    struct View { std::string name; float3 eye, target; float fov; int w, h; };

    void Save(const std::string& dir, const PoseFrame& f, const std::vector<View>& views,
              const std::vector<float3>* soilPos = nullptr, const std::vector<float3>* soilNrm = nullptr, const std::vector<uint32_t>* soilIdx = nullptr,
              const std::vector<float>* soilWet = nullptr)
    {
        std::filesystem::create_directories(dir);
        Writer w;
        std::string meshes, batches;
        for (int p = 0; p < (int)Part::Count; p++)
        {
            MeshData md = BuildPart((Part)p, 0);
            size_t op = w.Put(md.pos), on = w.Put(md.nrm), oc = w.Put(md.col), oi = w.Put(md.idx);
            char buf[512];
            std::snprintf(buf, sizeof buf, "%s{\"name\":\"%s\",\"group\":%d,\"v\":%d,\"i\":%d,\"pos\":%zu,\"nrm\":%zu,\"col\":%zu,\"idx\":%zu}",
                          p ? "," : "", PartName((Part)p), MaterialGroup((Part)p), md.Vertices(), (int)md.idx.size(), op, on, oc, oi);
            meshes += buf;
            const auto& L = f.list[p];
            if (L.empty()) continue;
            std::vector<float> inst;
            inst.reserve(L.size() * 16);
            for (const Inst& i : L)
            {
                float v[16] = { i.pos.x, i.pos.y, i.pos.z, i.fwd.x, i.fwd.y, i.fwd.z, i.up.x, i.up.y, i.up.z, i.scale.x, i.scale.y, i.scale.z, i.data.x, i.data.y, i.data.z, i.data.w };
                inst.insert(inst.end(), v, v + 16);
            }
            size_t ox = w.Put(inst);
            std::snprintf(buf, sizeof buf, "%s{\"mesh\":%d,\"n\":%zu,\"inst\":%zu}", batches.empty() ? "" : ",", p, L.size(), ox);
            batches += buf;
        }
        std::string soil = "null";
        if (soilPos && !soilPos->empty())
        {
            size_t op = w.Put(*soilPos), on = w.Put(*soilNrm), oi = w.Put(*soilIdx), ow = w.Put(*soilWet);
            char buf[256];
            std::snprintf(buf, sizeof buf, "{\"v\":%zu,\"i\":%zu,\"pos\":%zu,\"nrm\":%zu,\"idx\":%zu,\"wet\":%zu}", soilPos->size(), soilIdx->size(), op, on, oi, ow);
            soil = buf;
        }
        std::string vs;
        for (const View& v : views)
        {
            char buf[512];
            std::snprintf(buf, sizeof buf, "%s{\"name\":\"%s\",\"eye\":[%g,%g,%g],\"target\":[%g,%g,%g],\"fov\":%g,\"w\":%d,\"h\":%d}",
                          vs.empty() ? "" : ",", v.name.c_str(), v.eye.x, v.eye.y, v.eye.z, v.target.x, v.target.y, v.target.z, v.fov, v.w, v.h);
            vs += buf;
        }
        w.json = "{\"meshes\":[" + meshes + "],\"batches\":[" + batches + "],\"soil\":" + soil + ",\"views\":[" + vs + "]}";
        std::ofstream(dir + "/scene.json") << w.json;
        std::ofstream(dir + "/scene.bin", std::ios::binary).write(w.bin.data(), (std::streamsize)w.bin.size());
        std::printf("geschrieben: %s/scene.json (%d Instanzen, %.1f MB)\n", dir.c_str(), f.Total(), w.bin.size() / 1048576.0);
    }

    AntSim::AntBody MakeBody(float3 thorax, float s, float fill, float speed, float phase)
    {
        AntSim::AntBody b{};
        b.thorax = thorax;
        b.head = thorax + float3(0, 0, AntSim::AntShape::HeadToThorax * s);
        b.gaster = thorax - float3(0, 0, AntSim::AntShape::ThoraxToGaster * s);
        b.up = float3(0, 1, 0);
        b.scale = s;
        b.fill = fill;
        b.speed = speed;
        b.gaitPhase = phase;
        b.contactDist = 10.0f;
        b.init = 1;
        return b;
    }

    int Studio(const std::string& out)
    {
        PoseFrame f;
        PoseSettings ps; if (const char* sc = std::getenv("ANTVIS_SCAN")) ps.scanForm = sc[0] != '0'; // ANTVIS_SCAN=0: alter Kopf von Hand
        std::vector<AntSim::AntBody> bodies;
        bodies.reserve(16);
        std::vector<std::vector<float3>> joints;
        joints.reserve(16);
        auto ant = [&](float x, float z, float s, float fill, unsigned char state, float age, int pose, bool detail, bool grain, int broodStage, float dist,
                       const std::function<void(AntLook&)>& extra = nullptr)
        {
            float3 th(x, AntSim::AntShape::Ride * s, z);
            bodies.push_back(MakeBody(th, s, fill, pose < 2 ? 0.5f : 0.0f, pose == 1 ? 0.75f : 0.25f));
            std::vector<float3> j(AntSim::RigLayout::JointsPerAnt);
            RestJoints(pose, s, j.data());
            for (auto& p : j) p = p + th;
            joints.push_back(j);
            AntLook a;
            a.body = &bodies.back();
            a.joints = detail ? joints.back().data() : nullptr;
            a.state = state;
            a.gaitMode = pose < 2 ? AntSim::GaitMode::Walk : AntSim::GaitMode::Still;
            a.age = age;
            a.dist = dist;
            a.id = (unsigned)bodies.size() * 7919u;
            a.carryGrain = grain;
            a.grainSize = 0.09f;
            a.carryBroodStage = broodStage;
            a.carryBroodAge = 0.6f;
            if (extra) extra(a);
            AddAnt(f, a, ps);
        };
        using AntSim::AntState;
        ant(0.0f, 0.0f, 1.0f, 0.15f, AntState::Explore, 1e9f, 0, true, false, 0, 0);       // Arbeiterin
        ant(0.7f, 0.0f, 1.0f, 0.1f, AntState::Explore, 0.0f, 2, true, false, 0, 0);        // Jungtier (frisch geschlüpft)
        ant(1.4f, 0.0f, 1.05f, 1.0f, AntState::Rest, 1e9f, 2, true, false, 0, 0);          // voller Kropf
        ant(2.1f, 0.0f, 1.1f, 0.3f, AntState::Carry, 1e9f, 1, true, true, 0, 0);           // trägt Krümel
        ant(2.8f, 0.0f, 0.95f, 0.3f, AntState::BroodCarry, 1e9f, 0, true, false, 3, 0);    // trägt Kokon
        ant(4.0f, 0.0f, 1.8f, 0.6f, AntState::Queen, 1e9f, 2, true, false, 0, 0);          // Königin
        ant(5.2f, 0.0f, 1.0f, 0.2f, AntState::Explore, 1e9f, 0, false, false, 0, 10.0f);   // mittlere Form
        ant(5.8f, 0.0f, 1.0f, 0.2f, AntState::Explore, 1e9f, 2, false, false, 0, 1e9f);    // ferne Form
        // Brut-Häufchen
        for (int k = 0; k < 26; k++)
        {
            const int up = k < 16 ? 0 : k < 23 ? 1 : 2, ring = k - (up == 0 ? 0 : up == 1 ? 16 : 23); // Eierpäckchen in drei Lagen
            float a = k * 2.39996f, r = 0.018f * std::sqrt(ring + 0.4f);
            AddBrood(f, AntSim::Brood::Egg, float3(6.6f + r * std::cos(a), 0.026f * up, 0.15f + r * std::sin(a)), a, 0.5f, 0, (unsigned)k, 0.2f);
        }
        for (int k = 0; k < 6; k++)
            AddBrood(f, AntSim::Brood::Larva, float3(6.35f + 0.24f * (k % 3), 0.0f, -0.12f - 0.26f * (k / 3)), k * 1.7f, k / 5.0f, k / 5.0f, 100u + k, 0.9f);
        for (int k = 0; k < 4; k++)
            AddBrood(f, AntSim::Brood::Pupa, float3(7.15f + 0.24f * (k % 2), 0.0f, 0.1f - 0.36f * (k / 2)), 0.3f + (k % 2) * 0.35f, k == 3 ? 0.95f : 0.4f, 0, 200u + k, 0.1f);
        AddHoney(f, float3(8.2f, 0.0f, 0.0f), 4.0f);
        // Tote: eine auf der Seite, eine auf dem Rücken
        AddCorpse(f, float3(9.2f, 0.035f, 0.0f), float3(0, 0, 1), m::normalizesafe(float3(1.0f, 0.35f, 0.0f), float3(0, 1, 0)), 1.0f, 1u);
        AddCorpse(f, float3(9.8f, 0.05f, 0.1f), m::normalizesafe(float3(0.4f, 0, 1), float3(0, 0, 1)), float3(0, -1, 0), 1.0f, 2u);

        // Studien-Dokument (Paket F): Umgebung, Getragenes, Haltungen, Geschlechtstiere
        // Blattläuse in einer kleinen Kolonie, eine mit Honigtau-Tropfen, daneben eine melkende Arbeiterin
        for (int k = 0; k < 9; k++)
        {
            float a = k * 2.39996f, r = 0.17f * std::sqrt((float)k + 0.3f);
            float yaw = 0.4f + 0.5f * std::sin(k * 1.3f);
            AddAphid(f, float3(11.0f + r * std::cos(a), 0.0f, r * std::sin(a)), float3(std::sin(yaw), 0, std::cos(yaw)), float3(0, 1, 0),
                     k < 6 ? 0.18f : 0.10f, (unsigned)k, k == 2 ? 1.0f : 0.0f);
        }
        ant(11.0f, -0.45f, 1.0f, 0.7f, AntState::Explore, 1e9f, 2, true, false, 0, 0);   // Melkerin (voller Kropf)
        // Beute: liegende Fruchtfliege, eine frisch, eine zerkaut; Trägerin mit Beutestück
        AddPrey(f, float3(12.3f, 0.06f, 0.15f), float3(0, 0, 1), float3(0, 1, 0), 0.25f, 1u, 0.0f);
        AddPrey(f, float3(12.75f, 0.05f, 0.25f), m::normalizesafe(float3(1, 0, 0.3f), float3(1, 0, 0)), m::normalizesafe(float3(0.3f, 1, 0), float3(0, 1, 0)), 0.22f, 2u, 0.8f);
        ant(12.5f, -0.35f, 1.05f, 0.3f, AntState::Explore, 1e9f, 1, true, false, 0, 0, [](AntLook& a) { a.carryPreySize = 0.24f; });
        // Wasser trinken: Wassertropfen auf dem Boden, Arbeiterin mit Tropfen am Mund
        AddHoney(f, float3(13.6f, 0.0f, 0.2f), 2.5f, true);
        ant(13.6f, -0.25f, 1.0f, 0.3f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.drinkWater = true; });
        // Toilettenecke: mehrere Kotflecken, frisch bis alt; Arbeiterin mit Abfallkrümel
        for (int k = 0; k < 7; k++)
        {
            float a = k * 2.39996f, r = 0.07f * std::sqrt((float)k + 0.3f);
            AddFeces(f, float3(14.8f + r * std::cos(a), 0.0f, 0.1f + r * std::sin(a)), float3(0, 1, 0), 0.035f + 0.012f * (k % 3), (unsigned)k, k / 6.0f);
        }
        ant(14.8f, -0.35f, 1.0f, 0.2f, AntState::Explore, 1e9f, 0, true, false, 0, 0, [](AntLook& a) { a.carryWaste = true; });
        // Abfallhaufen mit Schimmel (jung weiß, alt grünlich)
        AddMold(f, float3(16.0f, 0.0f, 0.1f), float3(0, 1, 0), 0.12f, 0.5f, 1u, 0.1f);
        AddMold(f, float3(16.35f, 0.0f, 0.12f), float3(0, 1, 0), 0.09f, 1.0f, 2u, 0.9f);
        AddCorpse(f, float3(16.15f, 0.04f, 0.35f), float3(1, 0, 0), m::normalizesafe(float3(0, 0.35f, 1.0f), float3(0, 1, 0)), 1.0f, 3u);
        // Haltungen: Alarm (Mandibeln auf, Hinterleib gekrümmt) neben einer ruhigen Wache, fremde Ameise
        ant(17.4f, 0.0f, 1.0f, 0.3f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.alarm = 1.0f; });
        ant(18.0f, 0.0f, 1.0f, 0.3f, AntState::Explore, 1e9f, 2, true, false, 0, 0);
        ant(18.6f, 0.0f, 1.0f, 0.3f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.foreign = true; a.alarm = 0.5f; });
        // Geschlechtstiere: Jungkönigin geflügelt, Männchen geflügelt (nah und mittel), Kokon beim Schlüpfen
        ant(20.0f, 0.0f, 1.8f, 0.5f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.sex = 1; a.winged = true; });
        ant(21.3f, 0.0f, 1.05f, 0.2f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.sex = 2; a.winged = true; });
        ant(22.1f, 0.0f, 1.05f, 0.2f, AntState::Explore, 1e9f, 0, false, false, 0, 10.0f, [](AntLook& a) { a.sex = 2; a.winged = true; });
        AddBrood(f, AntSim::Brood::Pupa, float3(22.9f, 0.0f, 0.0f), 0.6f, 0.99f, 0, 300u, 0.1f);
        AddBrood(f, AntSim::Brood::Pupa, float3(23.3f, 0.0f, 0.1f), 1.2f, 1.0f, 0, 301u, 0.0f);
        // Schlaf (TaskState.asleep): links wach zum Vergleich, dann schlafende Arbeiterin und Königin
        ant(25.0f, 0.0f, 1.0f, 0.3f, AntState::Rest, 1e9f, 2, true, false, 0, 0);
        ant(25.8f, 0.0f, 1.0f, 0.3f, AntState::Rest, 1e9f, 4, true, false, 0, 0, [](AntLook& a) { a.asleep = true; });
        ant(26.9f, 0.0f, 1.8f, 0.5f, AntState::Queen, 1e9f, 4, true, false, 0, 0, [](AntLook& a) { a.asleep = true; });

        // Vier Königinnen aus verschiedenen Kolonien: Farbe, Plattenränder, Beine, Glanz und Umfang folgen aus dem Startwert
        for (int k = 0; k < 4; k++)
            ant(60.0f + 0.62f * (float)k, 0.0f, 1.8f, 0.5f, AntState::Queen, 1e9f, 2, true, false, 0, 0, [k](AntLook& a) { static const unsigned seeds[4] = { 7u, 19u, 9u, 26u }; a.colony = seeds[k]; });

        // Jungkönigin im Flug: der Flügelschlag als Schleier aus 36 dünnen Lagen (wie Intro/Core/IntroWalker.cpp)
        ant(46.0f, 0.0f, 1.8f, 0.5f, AntState::Explore, 1e9f, 2, true, false, 0, 0, [](AntLook& a) { a.sex = 1; });
        for (int l = 0; l < 36; l++)
            for (int sd = -1; sd <= 1; sd += 2)
            {
                const float lift = 0.12f + 0.95f * std::cos(3.14159265f * ((float)l + 0.5f) / 36.0f), len = 1.08f;
                const float3 aside(sd * std::cos(lift), std::sin(lift), 0.0f), back = aside * std::sin(1.45f) - float3(0, 0, 1) * std::cos(1.45f);
                Inst w;
                w.pos = float3(46.0f + sd * 0.012f, 0.24f, 0.0f); w.fwd = -back; w.up = float3(-sd * std::sin(lift), std::cos(lift), 0.0f);
                w.scale = float3(sd * len, len, len); w.data = float4(0.16f * (0.08f + 0.92f * m::saturate(1.5f * std::fabs(m::dot(w.up, m::normalize(float3(47.6f, 1.5f, 2.6f) - w.pos + w.fwd * 0.5f))))), 0, 0, 0);
                f.list[(int)Part::Wings].push_back(w);
            }

        // Lebende Futterinsekten: Fliege läuft, putzt sich, springt, ist gepackt, tot; Mehlwurm; Grille
        {
            using AntSim::PreyState; using AntSim::PreyKind;
            float3 spine[AntSim::InsectBody::Spine];
            auto insect = [&](int kind, unsigned char st, float3 at, float yaw, float dead, unsigned id) {
                InsectLook l;
                l.kind = kind; l.state = st; l.feet = at; l.up = float3(0, 1, 0); l.fwd = float3(std::sin(yaw), 0, std::cos(yaw));
                l.walked = 0.05f; l.speed = st == PreyState::Walk ? 0.9f : 0.0f; l.dead = dead; l.time = 1.3f + 0.7f * (float)id; l.id = id;
                for (int k = 0; k < AntSim::InsectBody::Spine; k++) spine[k] = at + l.fwd * (0.55f - 0.22f * (float)k) + float3(0.10f * std::sin(1.1f * (float)k), 0, 0.05f * std::sin(0.9f * (float)k));
                l.spine = spine;
                AddInsect(f, l);
            };
            {
                // Marienkäfer: läuft, frisst, geduckt, startet, fliegt
                for (int k = 0; k < 5; k++)
                {
                    AntSim::BeetleBody b;
                    const float yaw = k == 0 ? 2.5f : k == 1 ? 3.6f : 2.8f;
                    b.init = 1; b.feet = float3(36.0f + 1.4f * (float)k, k == 4 ? 0.55f : k == 3 ? 0.02f : 0.0f, 0.0f); b.fwd = float3(std::sin(yaw), 0, std::cos(yaw)); b.up = float3(0, 1, 0);
                    b.walked = 0.13f; b.speed = k == 0 ? 0.5f : 0.0f; b.eat = k == 1 ? 1.0f : 0.0f; b.duck = k == 2 ? 1.0f : 0.0f; b.wings = k == 3 ? 0.7f : k == 4 ? 1.0f : 0.0f; b.fly = k == 4 ? 1.0f : 0.0f;
                    f.Own(0x70000000u + (uint32_t)k);
                    AddBeetle(f, b, 1.3f, 0.11f);
                }
            }
            insect(PreyKind::FruitFly, PreyState::Walk, float3(26.0f, 0, 0), 0.9f, 0, 1u);
            insect(PreyKind::FruitFly, PreyState::Groom, float3(26.45f, 0, 0.05f), 2.4f, 0, 2u);
            insect(PreyKind::FruitFly, PreyState::Rest, float3(26.9f, 0, 0.0f), 4.2f, 0, 3u);
            insect(PreyKind::FruitFly, PreyState::Air, float3(27.35f, 0.12f, 0.1f), 1.8f, 0, 4u);
            insect(PreyKind::FruitFly, PreyState::Dead, float3(27.8f, 0, 0.0f), 1.0f, 1.0f, 5u);
            insect(PreyKind::FruitFly, PreyState::Held, float3(28.4f, 0, 0.0f), 1.3f, 0, 6u);
            ant(28.42f, -0.30f, 1.0f, 0.3f, AntState::Explore, 1e9f, 2, true, false, 0, 0);
            insect(PreyKind::Mealworm, PreyState::Walk, float3(29.6f, 0, 0.0f), 1.2f, 0, 7u);
            insect(PreyKind::Cricket, PreyState::Walk, float3(31.0f, 0, 0.0f), 2.2f, 0, 8u);
            {
                // engste Kurve, die die Simulation zulässt (gut 30° von Glied zu Glied)
                InsectLook l;
                l.kind = PreyKind::Mealworm; l.state = PreyState::Walk; l.feet = float3(33.0f, 0, 0); l.fwd = float3(1, 0, 0); l.up = float3(0, 1, 0);
                l.walked = 0.4f; l.speed = 0.2f; l.id = 9u;
                float3 q(33.35f, 0, 0.25f); float a = 0.0f;
                for (int k = 0; k < AntSim::InsectBody::Spine; k++) { spine[k] = q; q = q - float3(std::cos(a), 0, std::sin(a)) * 0.2024f; a += k < 3 ? 0.55f : -0.55f; }
                l.spine = spine;
                AddInsect(f, l);
            }
        }

        std::vector<View> v = {
            { "kaefer", float3(38.8f, 2.3f, -5.6f), float3(38.8f, 0.2f, 0.0f), 40.0f, 1800, 800 },
            { "kaefer_nah", float3(36.45f, 0.75f, -1.35f), float3(36.0f, 0.12f, 0.0f), 32.0f, 1400, 1000 },
            { "kaefer_flug", float3(41.9f, 1.25f, -1.9f), float3(41.4f, 0.65f, 0.0f), 40.0f, 1400, 1000 },
            { "kaefer_kopf", float3(37.3f, 0.35f, -1.1f), float3(37.35f, 0.10f, -0.1f), 32.0f, 1400, 1000 },
            { "fliegen", float3(26.9f, 0.55f, -1.15f), float3(26.9f, 0.05f, 0.0f), 40.0f, 1800, 800 },
            { "fliege_nah", float3(26.35f, 0.20f, -0.32f), float3(26.02f, 0.05f, 0.0f), 40.0f, 1200, 900 },
            { "fliege_oben", float3(26.9f, 0.62f, -0.05f), float3(26.9f, 0.05f, 0.0f), 40.0f, 1000, 800 },
            { "fliege_gepackt", float3(28.0f, 0.35f, -0.65f), float3(28.35f, 0.04f, -0.05f), 40.0f, 1200, 900 },
            { "mehlwurm", float3(29.6f, 0.65f, -1.2f), float3(29.6f, 0.05f, 0.0f), 40.0f, 1400, 800 },
            { "mehlwurm_kurve", float3(33.0f, 1.15f, -0.75f), float3(33.0f, 0.05f, 0.0f), 40.0f, 1400, 900 },
            { "grille", float3(31.5f, 0.45f, -1.1f), float3(31.0f, 0.12f, 0.0f), 40.0f, 1400, 900 },
            { "grille_nah", float3(31.75f, 0.42f, -0.38f), float3(31.16f, 0.16f, -0.10f), 34.0f, 1500, 1000 },
            { "grille_oben", float3(31.05f, 1.35f, 0.02f), float3(31.0f, 0.1f, 0.0f), 44.0f, 1400, 1000 },
            { "uebersicht"
, float3(4.1f, 2.2f, -4.6f), float3(4.1f, 0.0f, 0.0f), 40.0f, 1800, 700 },
            { "arbeiterin_schraeg", float3(0.45f, 0.30f, 0.42f), float3(0.0f, 0.04f, -0.01f), 40.0f, 1400, 1000 },
            { "arbeiterin_seite", float3(-0.65f, 0.06f, -0.02f), float3(0.0f, 0.04f, -0.02f), 35.0f, 1400, 800 },
            { "brust_nah", float3(0.24f, 0.17f, 0.10f), float3(0.0f, 0.045f, 0.0f), 32.0f, 1400, 1000 }, // Brust aus dem Scan, Hüften und Stielchen
            { "arbeiterin_oben", float3(0.0f, 0.85f, -0.05f), float3(0.0f, 0.0f, -0.03f), 35.0f, 1000, 1200 },
            { "kopf_nah", float3(0.16f, 0.12f, 0.33f), float3(0.0f, 0.05f, 0.12f), 30.0f, 1200, 900 },
            { "jungtier_kropf_last", float3(1.8f, 0.7f, -1.4f), float3(1.75f, 0.03f, 0.0f), 40.0f, 1600, 900 },
            { "gesicht", float3(2.1f, 0.10f, 0.62f), float3(2.1f, 0.045f, 0.12f), 30.0f, 1200, 900 },
            { "gesicht_frei", float3(0.05f, 0.17f, 0.46f), float3(0.0f, 0.045f, 0.13f), 24.0f, 1200, 900 }, // Gesicht ohne Last, wie auf den Makrofotos
            { "spiel_vorn", float3(-0.01f, 0.075f, 0.50f), float3(0.0f, 0.040f, 0.13f), 22.0f, 1200, 900 }, // Kamera wie 98_vorn_2 in PC-Runde 22, dazu ANTVIS_LICHT=natur
            { "gesicht_foto", float3(0.0f, 0.40f, 0.36f), float3(0.0f, 0.045f, 0.125f), 20.0f, 1200, 900 }, // Blick senkrecht aufs Gesicht, wie auf den Makrofotos
            { "maul", float3(0.03f, -0.06f, 0.50f), float3(0.0f, 0.035f, 0.13f), 18.0f, 1200, 900 }, // von vorn und etwas unten: Kiefer auf Kante, Mundhöhle
            { "fuehler_nah", float3(0.05f, 0.24f, 0.24f), float3(0.02f, 0.065f, 0.125f), 14.0f, 1200, 900 }, // Fühlergrube
            { "kopf_seite", float3(-0.42f, 0.05f, 0.14f), float3(0.0f, 0.045f, 0.14f), 24.0f, 1200, 900 },
            { "kopf_unten", float3(-0.15f, -0.25f, 0.30f), float3(0.0f, 0.045f, 0.13f), 24.0f, 1200, 900 },
            { "kruemel", float3(2.22f, 0.20f, 0.42f), float3(2.1f, 0.05f, 0.15f), 32.0f, 1200, 900 },
            { "koenigin", float3(4.9f, 0.7f, 0.9f), float3(4.0f, 0.1f, -0.15f), 40.0f, 1400, 1000 },
            { "brut", float3(6.85f, 1.1f, -1.0f), float3(6.85f, 0.02f, -0.08f), 40.0f, 1400, 1000 },
            { "eier", float3(6.6f, 0.20f, -0.10f), float3(6.6f, 0.03f, 0.15f), 40.0f, 1400, 1000 },
            { "kokon", float3(7.25f, 0.42f, -0.52f), float3(7.25f, 0.03f, -0.08f), 48.0f, 1400, 1000 },
            { "tote", float3(9.5f, 0.5f, -0.55f), float3(9.5f, 0.02f, 0.05f), 40.0f, 1200, 800 },
            { "fern_formen", float3(5.5f, 0.35f, -0.75f), float3(5.5f, 0.03f, 0.0f), 40.0f, 1200, 700 },
            { "studie_uebersicht", float3(17.2f, 2.6f, -5.4f), float3(17.2f, 0.0f, 0.0f), 40.0f, 1800, 700 },
            { "blattlaeuse", float3(11.1f, 0.45f, -0.95f), float3(11.0f, 0.03f, -0.15f), 40.0f, 1400, 1000 },
            { "blattlaus_nah", float3(11.45f, 0.30f, -0.55f), float3(11.0f, 0.03f, 0.05f), 30.0f, 1200, 900 },
            { "beute_wasser", float3(13.0f, 0.8f, -1.3f), float3(13.0f, 0.03f, 0.0f), 40.0f, 1600, 900 },
            { "kot_schimmel", float3(15.5f, 0.75f, -1.1f), float3(15.5f, 0.02f, 0.1f), 40.0f, 1600, 900 },
            { "schimmel_nah", float3(16.25f, 0.30f, -0.35f), float3(16.2f, 0.04f, 0.15f), 35.0f, 1200, 900 },
            { "alarm_fremd", float3(18.0f, 0.55f, -1.0f), float3(18.0f, 0.04f, 0.0f), 40.0f, 1600, 900 },
            { "alarm_seite", float3(16.75f, 0.07f, -0.02f), float3(17.4f, 0.04f, -0.02f), 35.0f, 1400, 800 },
            { "fluegelschlag", float3(47.6f, 1.5f, 2.6f), float3(46.0f, 0.15f, 0.0f), 40.0f, 1600, 900 },
            { "gefluegelte_fern", float3(21.0f, 5.0f, -9.0f), float3(21.2f, 0.06f, 0.0f), 30.0f, 1600, 900 },
            { "gefluegelte", float3(21.0f, 0.9f, -1.6f), float3(21.2f, 0.06f, 0.0f), 40.0f, 1600, 900 },
            { "koeniginnen", float3(60.95f, 1.75f, 0.35f), float3(60.93f, 0.0f, -0.10f), 60.0f, 1400, 1000 },
            { "hinterleib", float3(0.52f, 0.30f, -0.05f), float3(0.0f, 0.05f, -0.22f), 30.0f, 1400, 1000 },
            { "unten", float3(0.22f, -0.42f, 0.10f), float3(0.0f, 0.04f, 0.0f), 40.0f, 1400, 1000 },
            { "fluegel_nah", float3(20.45f, 0.42f, -0.85f), float3(20.0f, 0.07f, -0.35f), 32.0f, 1400, 1000 },
            { "koenigin_fluegel", float3(20.6f, 0.55f, 0.6f), float3(20.0f, 0.08f, -0.25f), 40.0f, 1400, 1000 },
            { "koenigin_oben", float3(20.0f, 1.6f, -0.2f), float3(20.0f, 0.0f, -0.25f), 35.0f, 1000, 1200 },
            { "schlupf", float3(23.1f, 0.35f, -0.5f), float3(23.1f, 0.03f, 0.05f), 35.0f, 1200, 900 },
            { "schlaf", float3(26.0f, 0.55f, -1.1f), float3(26.0f, 0.04f, 0.0f), 40.0f, 1600, 900 },
            { "schlaf_kopf", float3(25.65f, 0.12f, 0.45f), float3(25.8f, 0.04f, 0.12f), 30.0f, 1200, 900 },
        };
        Save(out, f, v);
        return 0;
    }

    struct Opt { std::string out; float minutes = 60.0f; unsigned seed = 1; int ants = 0; float detailDist = -1.0f; int maxDetailed = 150; bool year = false; float lapse = 0.0f; bool noGrow = false; bool beetle = false; std::string place; };

    Opt Parse(int argc, char** argv, int start)
    {
        Opt o;
        for (int i = start; i < argc; i++)
        {
            std::string a = argv[i];
            auto next = [&]() { if (i + 1 >= argc) { std::fprintf(stderr, "%s braucht einen Wert\n", a.c_str()); std::exit(2); } return std::string(argv[++i]); };
            if (a == "--minutes") o.minutes = std::stof(next());
            else if (a == "--hours") o.minutes = std::stof(next()) * 60.0f;
            else if (a == "--seed") o.seed = (unsigned)std::stoul(next());
            else if (a == "--ants") o.ants = std::stoi(next());
            else if (a == "--detail-dist") o.detailDist = std::stof(next());
            else if (a == "--max-detailed") o.maxDetailed = std::stoi(next());
            else if (a == "--zeitraffer") o.lapse = std::stof(next()); // Kolonietage laufen so viel schneller
            else if (a == "--no-grow") o.noGrow = true; // alle Ameisen-Plätze von Anfang an erwachsen (wie ant.bench)
            else if (a == "--kaefer") o.beetle = true; // Marienkäfer rufen und warten, bis Ameisen an ihm sind (Ansicht "marienkaefer")
            else if (a == "--ort") o.place = next(); // eingang, koenigin oder foto0 bis foto3 (Foto-Kamera wie ant.foto): Kamera dorthin statt an die Scheibe
            else if (a == "--year") o.year = true; // Lebenslauf (Paket J) an: Geflügelte, Brut nach Wärmesumme
            else if (o.out.empty() && a[0] != '-') o.out = a;
            else { std::fprintf(stderr, "Unbekannte Option %s\n", a.c_str()); std::exit(2); }
        }
        return o;
    }

    int Colony(const Opt& o)
    {
        AntSim::SoilSettings soil;
        AntSim::AntSettings antS;
        AntSim::MotionSettings mot;
        if (o.ants > 0) antS.antCount = o.ants;
        antS.year.yearOn = antS.year.yearOn || o.year;
        if (o.noGrow) antS.colonyGrows = false;
        if (!o.place.empty() && o.ants > 0) antS.startWorkers = o.ants; // gleich eine volle Kolonie
        if (o.lapse > 0.0f) antS.colony.timeLapse = o.lapse;
        AntSim::SimWorld w;
        w.Init(&soil, &antS, o.seed, &mot);
        long long ticks = (long long)std::llround(o.minutes * 60.0 / AntSim::SimWorld::TickSeconds);
        auto t0 = std::chrono::steady_clock::now();
        for (long long k = 0; k < ticks; k += 200) w.Step((int)std::min<long long>(200, ticks - k));
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("Kolonie: %.0f min in %.1f s simuliert, %d Ameisen-Plätze\n", o.minutes, secs, w.Ants.Ants.Length());

        if (o.beetle)
        {
            w.Habitat.Keeper(AntSim::KeeperAction::Beetle, 1.0f);
            int s1 = 0;
            for (; s1 < 1800 && !(w.Habitat.Ladybird.OnPlant() && (w.Habitat.Ladybird.attackers > 0 || w.Habitat.LadybirdBody.eat > 0.9f)); s1++)
            { w.Step((int)std::lround(1.0f / AntSim::SimWorld::TickSeconds)); }
            const auto& lb = w.Habitat.LadybirdBody;
            std::printf("Marienkäfer: nach %d s Zustand %d, Ameisen daran %d, fressen %.2f, geduckt %.2f, init %d\n", s1, (int)w.Habitat.Ladybird.state, (int)w.Habitat.Ladybird.attackers, lb.eat, lb.duck, (int)lb.init);
        }

        const AntSim::GridInfo& g = w.Soil.Grid;
        // Kamera: dichteste Stelle an der vorderen Scheibe (Ameisen bis 4 mm hinter dem Glas)
        AntSim::AntRigSystem rig;
        rig.Ensure(w.Ants.Ants.Length());
        const float dt = 1.0f / 30.0f;
        for (int fr = 0; fr < 15; fr++) { if (fr % 2 == 0) w.Step(1); w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil); }
        float3 best(0, g.size.y * g.cell * 0.5f, g.origin.z);
        int bestN = -1;
        const auto& B = w.Motion.Bodies;
        for (int i = 0; i < w.Ants.Ants.Length(); i++)
        {
            if (w.Ants.Ants[i].state == AntSim::AntState::Unborn || B[i].init == 0) continue;
            if (B[i].thorax.z - g.origin.z > 0.4f) continue;
            int nn = 0;
            for (int j = 0; j < w.Ants.Ants.Length(); j++)
                if (B[j].init && w.Ants.Ants[j].state != AntSim::AntState::Unborn && m::distancesq(B[i].thorax, B[j].thorax) < 0.8f * 0.8f && B[j].thorax.z - g.origin.z < 0.5f) nn++;
            if (nn > bestN) { bestN = nn; best = B[i].thorax; }
        }
        float3 target(best.x, best.y, g.origin.z + 0.15f);
        float3 cam = target + float3(0.15f, 0.25f, -3.2f);
        if (o.place == "eingang")
        {
            // dichteste Stelle an der Oberfläche, von schräg oben
            int most = -1;
            for (int i = 0; i < w.Ants.Ants.Length(); i++)
            {
                if (B[i].init == 0 || !AntSim::AntUtil::AtSurface(g, w.Soil.HeightMap, w.Soil.InitialHeight, w.Ants.Ants[i].cell)) continue;
                int nn = 0;
                for (int j = 0; j < w.Ants.Ants.Length(); j++) if (B[j].init && m::distancesq(B[i].thorax, B[j].thorax) < 0.8f * 0.8f) nn++;
                if (nn > most) { most = nn; target = B[i].thorax; }
            }
            cam = target + float3(0.7f, 1.9f, -2.2f);
        }
        else if (o.place == "koenigin")
        {
            target = B[0].thorax;
            cam = target + float3(0.3f, 0.6f, -2.6f);
        }
        // 3 s Bewegung (Beine sollen eingeschwungen sein)
        for (int fr = 0; fr < 90; fr++)
        {
            w.Motion.FocusNearest(w.Ants, cam, 800, 3.0f, dt); // Kollision wie im Spiel: nah an der Kamera genauer
            if (fr % 2 == 0) w.Step(1);
            w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
            SelectDetail(w, rig, cam, o.detailDist > 0.0f ? o.detailDist : mot.detailDistance, mot.maxDetailed);
            rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
        }
        PoseFrame f;
        PoseSettings ps; if (const char* sc = std::getenv("ANTVIS_SCAN")) ps.scanForm = sc[0] != '0'; // ANTVIS_SCAN=0: alter Kopf von Hand
        if (const char* av = std::getenv("ANTVIS_AUSWEICHEN")) ps.avoidAnts = std::atoi(av); // so viele Ameisen führen Beine an Nachbarinnen vorbei
        ps.callowAge = antS.callowAge;
        ps.eggSeconds = antS.eggSeconds; ps.larvaSeconds = antS.larvaSeconds; ps.pupaSeconds = antS.pupaSeconds;
        AntSim::CutInfo cut;
        cut.topY = w.Soil.SoilTop;
        if (o.place == "koenigin") cut.depth = m::max(0, g.WorldToCell(target).z); // Erde davor aufschneiden
        // Foto-Kamera wie ant.foto im Spiel (AntRideCam.h): sucht sich einen freien Platz am Tier
        const int fotoKind = o.place.rfind("foto", 0) == 0 ? std::atoi(o.place.c_str() + 4) : -1;
        int fotoAnt = -1; float fotoFov = 38.0f;
        AntCam::Motif motif{};
        auto shoot = [&]
        {
            if (fotoKind < 0) return;
            auto soilAt = [&](const float3& p) { const int3 c = g.WorldToCell(p); return g.InBounds(c) && w.Soil.Cells[g.Index(c)] != AntSim::CellType::Air; };
            auto outside = [&](int i) { const auto st = w.Ants.Ants[i].state; const int3 c = g.WorldToCell(B[i].thorax);
                return st != AntSim::AntState::Unborn && st != AntSim::AntState::Queen && g.InBounds(c) && c.y > w.Soil.HeightMap[c.x + g.size.x * c.z]; };
            fotoAnt = fotoKind >= 2 ? 0 : AntCam::PickModel(B, w.Ants.Ants.Length(), outside, [](int) { return 0.0f; });
            if (fotoAnt >= 0)
            {
                motif = AntCam::PhotoOf(B[fotoAnt], fotoKind);
                const AntCam::Shot shot = AntCam::FindShot(B[fotoAnt], motif, soilAt, [](const float3&, const float3&) { return 0.0f; });
                cam = shot.eye; target = shot.at;
                fotoFov = 2.0f / 0.0174533f * std::atan(std::tan(shot.fov * 0.5f * 0.0174533f) * 0.625f); // Unreal misst waagrecht, hier senkrecht
                std::printf("Foto %d: Ameise %d, %.2f von %.2f cm weit weg, Güte %.2f, Kamera %s\n", fotoKind, fotoAnt, shot.reach, motif.dist, shot.score, soilAt(cam) ? "IN DER ERDE" : "frei");
                for (int fr = 0; fr < 12; fr++) { SelectDetail(w, rig, cam, mot.detailDistance, mot.maxDetailed); rig.Schedule(&w.Motion, &w.Ants, &w.Soil); }
            }
        };
        shoot();
        // Zitter-Prüfung: springt ein Tier Bild für Bild hin und her (TSR verwirft dann die Vorgeschichte -> Rauschen)?
        {
            PoseFrame zf;
            std::unordered_map<uint32_t, std::vector<float3>> track; // Besitzer -> Lage des ersten Teils je Bild
            const int frames = 60;
            // erst einschwingen: die Brut rückt sich zurecht, die Körper stoßen an ihrer gezeichneten Lage an
            for (int fr = 0; fr < 180; fr++)
            {
                if (fr % 2 == 0) w.Step(1);
                w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
                zf.Tick(dt);
                BuildFrame(zf, w, rig, cut, cam, ps);
                ShareBrood(zf, w);
            }
            for (int fr = 0; fr < frames; fr++)
            {
                if (fr % 2 == 0) w.Step(1);
                w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
                SelectDetail(w, rig, cam, o.detailDist > 0.0f ? o.detailDist : mot.detailDistance, mot.maxDetailed);
                rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
                zf.Tick(dt);
                BuildFrame(zf, w, rig, cut, cam, ps);
                ShareBrood(zf, w);
                std::unordered_map<uint32_t, bool> seen;
                for (int pt = 0; pt < (int)Part::Count; pt++)
                    for (const Inst& in : zf.list[pt])
                    {
                        uint32_t ow = (uint32_t)(in.key >> 16);
                        if ((in.key & 0xFFFF) != 0 || seen[ow]) continue;
                        seen[ow] = true;
                        auto& t = track[ow];
                        if ((int)t.size() == fr) t.push_back(in.pos);
                    }
            }
            f = zf; // Brut weiter von hier (sonst läge sie in den Prüfungen unten anders als beim Einschwingen)
            float3 qpos(0, 0, 0);
            if (w.Ants.Ants.Length() > 0) qpos = w.Motion.Bodies[0].thorax;
            struct Z { uint32_t o; float back, path, net; float3 at; };
            std::vector<Z> zs;
            for (auto& kv : track)
            {
                const auto& t = kv.second;
                if ((int)t.size() < frames) continue;
                float back = 0, path = 0;
                for (int k = 1; k < frames; k++)
                {
                    float3 d = t[k] - t[k - 1];
                    path += m::length(d);
                    if (k >= 2 && m::dot(d, t[k - 1] - t[k - 2]) < 0.0f) back += m::length(d);
                }
                zs.push_back({ kv.first, back, path, m::distance(t[0], t[frames - 1]), t[frames - 1] });
            }
            float liceBack = 0.0f, liceMost = 0.0f;
            for (const Z& z : zs)
                if ((z.o >> 28) == 4u) { liceBack += z.back; liceMost = std::max(liceMost, z.back); }
            std::printf("Läuse-Zittern: %.2f cm rückwärts in 2 s (alle zusammen), eine Laus höchstens %.2f cm\n", liceBack, liceMost);
            std::sort(zs.begin(), zs.end(), [](const Z& a, const Z& b) { return a.back > b.back; });
            int jit = 0;
            for (const Z& z : zs) if (z.back > 0.02f) jit++; // > 0,2 mm Rückwärts-Sprünge in 2 s
            std::printf("Zitter-Prüfung: %d von %d Tieren springen hin und her (Rückwärts-Weg > 0,2 mm in 2 s)\n", jit, (int)zs.size());
            for (int k = 0; k < (int)zs.size() && k < 5; k++)
                std::printf("  Besitzer %08x: rückwärts %.3f cm, Weg %.3f cm, netto %.3f cm, %.2f cm von der Königin\n",
                    zs[k].o, zs[k].back, zs[k].path, zs[k].net, m::distance(zs[k].at, qpos));
            int nearQ = 0; float nearBack = 0, nearMax = 0;
            for (const Z& z : zs)
                if (m::distance(z.at, qpos) < 1.0f && (z.o & 0xF0000000u) == 0x10000000u) { nearQ++; nearBack += z.back; nearMax = std::max(nearMax, z.back); }
            std::printf("  bei der Königin (< 1 cm): %d Ameisen, rückwärts zusammen %.3f cm, höchstens %.3f cm\n", nearQ, nearBack, nearMax);
            if (std::getenv("ANTVIS_DBG") && !zs.empty())
            {
                uint32_t pick = zs[0].o;
                for (const Z& z : zs) if (m::distance(z.at, qpos) < 1.0f && (z.o & 0xF0000000u) == 0x10000000u) { pick = z.o; break; }
                std::printf("    Verlauf von %08x:\n", pick);
                const auto& t = track[pick];
                for (int k = 1; k < frames; k++)
                {
                    float3 d = t[k] - t[k - 1];
                    std::printf("    Bild %2d: %+.3f %+.3f %+.3f\n", k, d.x, d.y, d.z);
                }
            }
        }
        // Vorschau der Geflügelten (Paket J): gibt es zu dieser Jahreszeit keine, zwei Probe-Tiere an die Scheibe setzen
        int sexualsShown = 0;
        float3 sexualAt(0, 0, 0);
        if (o.place.empty() && w.Year.On && w.Year.Sexuals.Length() >= 2)
        {
            for (int k = 0; k < w.Year.Sexuals.Length(); k++) sexualsShown += w.Year.Sexuals[k].state != AntSim::Sexual::None;
            if (sexualsShown == 0)
            {
                int3 c0 = g.WorldToCell(target + float3(0.35f, 0.0f, 0.0f));
                for (int k = 0; k < 2; k++)
                {
                    AntSim::Sexual& x = w.Year.Sexuals[k];
                    x.cell = x.prev = c0 + int3(k * 6, 0, 1);
                    for (int y = 0; y < 30 && w.Soil.Grid.InBounds(x.cell) && w.Soil.Cells[g.Index(x.cell)] != 0; y++) x.cell.y++, x.prev.y++;
                    x.state = AntSim::Sexual::Nest;
                    x.caste = k == 0 ? AntSim::Caste::Gyne : AntSim::Caste::Male;
                }
                std::printf("Geflügelte: keine im Nest, 2 Probe-Tiere gesetzt\n");
            }
            else std::printf("Geflügelte: %d\n", sexualsShown);
            for (int k = 0; k < w.Year.Sexuals.Length(); k++)
                if (w.Year.Sexuals[k].state != AntSim::Sexual::None) { sexualAt = g.Center(w.Year.Sexuals[k].cell); break; }
        }
        {
            // Kosten der Brut-Einpassung: erstes Bild rechnet alle neu, danach nur geänderte (gemerkt)
            auto tA = std::chrono::steady_clock::now();
            BuildFrame(f, w, rig, cut, cam, ps);
            int fitFirst = f.fitCount;
            auto tB = std::chrono::steady_clock::now();
            BuildFrame(f, w, rig, cut, cam, ps);
            auto tC = std::chrono::steady_clock::now();
            std::printf("Bild bauen: erstes %.2f ms (%d Einpassungen), danach %.2f ms (%d)\n",
                std::chrono::duration<double, std::milli>(tB - tA).count(), fitFirst,
                std::chrono::duration<double, std::milli>(tC - tB).count(), f.fitCount);
            // Preis des Ausweichens: abwechselnd mit verschieden vielen ausweichenden Tieren, je ein schneller von 60 Läufen
            const int many[] = { 0, 50, 100, 200, 300 };
            std::vector<double> ms[5]; // ungerade Zahl: Häufchen rücken nur jedes zweite Bild
            for (int r = 0; r < 60; r++)
                for (int k = 0; k < 5; k++)
                {
                    PoseSettings p2 = ps; p2.avoidAnts = many[k];
                    auto vor = std::chrono::steady_clock::now();
                    BuildFrame(f, w, rig, cut, cam, p2);
                    ms[k].push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - vor).count());
                }
            std::printf("Ausweichen:");
            for (int k = 0; k < 5; k++) { std::sort(ms[k].begin(), ms[k].end()); std::printf(" %d Tiere %.2f ms,", many[k], ms[k][10]); }
            std::printf("\n");
            for (int r = 0; r < 60; r++) BuildFrame(f, w, rig, cut, cam, ps); // der gemerkte Versatz der Glieder folgt weich
        }
        // Prüfung fürs Röntgen: ragen Larven/Kokons (Enden, Flanken, Unterseite) in festen Boden?
        {
            // gegen die Röntgen-Hülle (geglättete Kammerwand), wie sie im Spiel gezeichnet wird
            auto solid = [&](float3 p) { return XRayHullSolid(w, p); };
            int checked = 0, poking = 0;
            for (Part pt : { Part::Larva, Part::Cocoon, Part::Egg, Part::QueenGaster })
                for (const Inst& in : f.list[(int)pt])
                {
                    if (cut.IsCut(g.WorldToCell(in.pos), g.size)) continue;
                    float3 fw = m::normalizesafe(in.fwd, float3(0, 0, 1)), u = m::normalizesafe(in.up, float3(0, 1, 0));
                    float3 sd = m::normalizesafe(m::cross(u, fw), float3(1, 0, 0));
                    float L, Rr;
                    if (pt == Part::QueenGaster) { L = 0.16f * in.scale.z; Rr = 0.075f * in.scale.x; }
                    else if (pt == Part::Egg) { L = 0.4f * in.scale.z; Rr = 0.3f * in.scale.x; }
                    else { L = in.scale.z * 0.45f; Rr = in.scale.x * (pt == Part::Larva ? 0.16f : 0.17f); }
                    checked++;
                    bool bad = solid(in.pos + fw * L) || solid(in.pos - fw * L) || solid(in.pos - u * Rr) || solid(in.pos + u * Rr);
                    for (int q = 0; q < 8 && !bad; q++)
                    {
                        float an = q * 0.785398f;
                        float3 rv = (sd * std::cos(an) + u * std::sin(an)) * Rr;
                        bad = solid(in.pos + rv) || solid(in.pos + fw * (L * 0.5f) + rv * 0.8f) || solid(in.pos - fw * (L * 0.5f) + rv * 0.8f);
                    }
                    if (bad)
                    {
                        poking++;
                        if (std::getenv("ANTVIS_DBG"))
                        {
                            int3 cc = g.WorldToCell(in.pos);
                            std::printf("  ragt: Teil %d bei %.2f %.2f %.2f (Zelle %d %d %d), Länge %.3f, Ende+ %d Ende- %d unten %d oben %d\n", (int)pt, in.pos.x, in.pos.y, in.pos.z,
                                cc.x, cc.y, cc.z, in.scale.z, (int)solid(in.pos + fw * L), (int)solid(in.pos - fw * L), (int)solid(in.pos - u * Rr), (int)solid(in.pos + u * Rr));
                        }
                    }
                }
            // Blattläuse, in denen eine Ameise steckt (Brust/Hinterleib näher als Laus- plus Körperradius)
            int lice = 0, liceHit = 0, antsAtStem = 0;
            for (int i = 0; i < w.Ants.Ants.Length(); i++)
            {
                const auto& bd = w.Motion.Bodies[i];
                if (!bd.init || w.Ants.Ants[i].state == AntSim::AntState::Unborn) continue;
                bool near = false;
                for (const Inst& in : f.list[(int)Part::Aphid]) if (m::distance(in.pos, bd.thorax) < 0.4f) { near = true; break; }
                antsAtStem += near;
            }
            for (const Inst& in : f.list[(int)Part::Aphid])
            {
                lice++;
                for (int i = 0; i < w.Ants.Ants.Length(); i++)
                {
                    const auto& bd = w.Motion.Bodies[i];
                    if (!bd.init || w.Ants.Ants[i].state == AntSim::AntState::Unborn) continue;
                    float rr = 0.06f + 0.05f * in.scale.x / 0.16f;
                    if (m::distance(in.pos, bd.thorax) < rr || m::distance(in.pos, bd.gaster) < rr + 0.015f || m::distance(in.pos, bd.head) < rr - 0.005f) { liceHit++; break; }
                }
            }
            std::printf("Läuse-Prüfung: %d von %d Blattläusen stecken in einer Ameise (%d Ameisen bei den Läusen)\n", liceHit, lice, antsAtStem);
            if ((antsAtStem == 0 || std::getenv("ANTVIS_LAUS")) && lice > 0)
            {
                // Probe: 8 Ameisen mitten in die Läuse setzen (am Stängel hinauf laufend), Bild neu bauen, nochmals zählen
                std::vector<float3> seats;
                for (const Inst& in : f.list[(int)Part::Aphid]) seats.push_back(in.pos);
                std::vector<AntSim::AntBody> real;
                for (int i = 0; i < w.Ants.Ants.Length(); i++) real.push_back(w.Motion.Bodies[i]);
                int moved = 0;
                for (int i = 1; i < w.Ants.Ants.Length() && moved < 8; i++)
                {
                    auto& bd = w.Motion.Bodies[i];
                    if (!bd.init || w.Ants.Ants[i].state == AntSim::AntState::Unborn) continue;
                    float3 p = seats[(size_t)(moved * 7) % seats.size()];
                    bd.thorax = p; bd.head = p + float3(0, 0.12f, 0); bd.gaster = p - float3(0, 0.14f, 0);
                    moved++;
                }
                f.broodFit.clear();
                // 2 s lang wippen die Ameisen leicht; springen die Läuse dabei hin und her?
                std::vector<float3> p0, p1;
                float hop = 0.0f, jump = 0.0f;
                for (int fr = 0; fr < 180; fr++)
                {
                    for (int i = 1, q = 0; i < w.Ants.Ants.Length() && q < moved; i++)
                    {
                        auto& bd = w.Motion.Bodies[i];
                        if (!bd.init || w.Ants.Ants[i].state == AntSim::AntState::Unborn) continue;
                        const float3 d(0.0006f * std::cos(fr * 0.1f + (float)q), 0.0008f * std::sin(fr * 0.07f + (float)q), 0.0f);
                        bd.thorax = bd.thorax + d; bd.head = bd.head + d; bd.gaster = bd.gaster + d;
                        q++;
                    }
                    BuildFrame(f, w, rig, cut, cam, ps);
                    std::vector<float3> p2;
                    for (const Inst& in : f.list[(int)Part::Aphid]) p2.push_back(in.pos);
                    if (fr >= 120 && p0.size() == p2.size() && p1.size() == p2.size())
                        for (size_t q = 0; q < p2.size(); q++)
                        {
                            const float3 d = p2[q] - p1[q];
                            jump = std::max(jump, m::length(d));
                            if (m::dot(d, p1[q] - p0[q]) < 0.0f) hop += m::length(d);
                        }
                    p0 = p1; p1 = p2;
                }
                std::printf("Läuse-Sprünge: %.3f cm hin und her in 60 Bildern (alle zusammen), größter Schritt %.4f cm\n", hop, jump);
                int hit2 = 0;
                for (const Inst& in : f.list[(int)Part::Aphid])
                    for (int i = 0; i < w.Ants.Ants.Length(); i++)
                    {
                        const auto& bd = w.Motion.Bodies[i];
                        if (!bd.init || w.Ants.Ants[i].state == AntSim::AntState::Unborn) continue;
                        float rr = 0.06f + 0.05f * in.scale.x / 0.16f;
                        if (m::distance(in.pos, bd.thorax) < rr || m::distance(in.pos, bd.gaster) < rr + 0.015f || m::distance(in.pos, bd.head) < rr - 0.005f)
                        {
                            hit2++;
                            if (std::getenv("ANTVIS_DBG")) std::printf("  Laus %.2f %.2f %.2f  Ameise %d Brust %.3f Hinterleib %.3f Kopf %.3f rr %.3f\n", in.pos.x, in.pos.y, in.pos.z, i,
                                m::distance(in.pos, bd.thorax), m::distance(in.pos, bd.gaster), m::distance(in.pos, bd.head), rr);
                            break;
                        }
                    }
                std::printf("Läuse-Probe: %d Ameisen mitten in die Läuse gesetzt, danach stecken %d Läuse in einer Ameise\n", moved, hit2);
                // zurück: sonst messen die Prüfungen unten (und die Bilder) versetzte Körper mit den Beinen am alten Platz
                for (int i = 0; i < w.Ants.Ants.Length(); i++) w.Motion.Bodies[i] = real[(size_t)i];
                f.broodFit.clear();
                BuildFrame(f, w, rig, cut, cam, ps);
            }
            if (std::getenv("ANTVIS_DBG"))
                for (const Inst& in : f.list[(int)Part::QueenGaster])
                {
                    std::printf("  Hinterleib %.2f %.2f %.2f fwd %.2f %.2f %.2f, origin z %.2f; Schnitt y/z (x fest), # = Wand:\n", in.pos.x, in.pos.y, in.pos.z, in.fwd.x, in.fwd.y, in.fwd.z, g.origin.z);
                    for (int iy = 6; iy >= -6; iy--)
                    {
                        std::printf("   y%+.2f ", iy * 0.05f);
                        for (int iz = 0; iz < 24; iz++)
                        {
                            float3 p(in.pos.x, in.pos.y + iy * 0.05f, g.origin.z + iz * 0.025f);
                            std::printf("%c", solid(p) ? '#' : (std::fabs(p.z - in.pos.z) < 0.013f && iy == 0 ? 'Q' : '.'));
                        }
                        std::printf("\n");
                    }
                    std::printf("  Schnitt y/x (z fest):\n");
                    for (int iy = 6; iy >= -6; iy--)
                    {
                        std::printf("   y%+.2f ", iy * 0.05f);
                        for (int ix = -16; ix <= 16; ix++)
                        {
                            float3 p(in.pos.x + ix * 0.025f, in.pos.y + iy * 0.05f, in.pos.z);
                            std::printf("%c", solid(p) ? '#' : (ix == 0 && iy == 0 ? 'Q' : '.'));
                        }
                        std::printf("\n");
                    }
                }
            {
                // schwebende Ameisen: kein fester Boden/Glas innerhalb 2 Zellen um die Brust (Körper und logische Zelle)
                auto solidCell = [&](int3 c) { if (!g.InBounds(c)) return c.y >= 0 && c.y < g.size.y + 40 ? (c.y < g.size.y) : false; return w.Soil.Cells[g.Index(c)] != AntSim::CellType::Air; };
                int floatBody = 0, floatLogic = 0, alive = 0, onAnts = 0;
                for (int i = 0; i < w.Ants.Ants.Length(); i++)
                {
                    const auto& a = w.Ants.Ants[i];
                    const auto& bd = w.Motion.Bodies[i];
                    if (a.state == AntSim::AntState::Unborn || !bd.init) continue;
                    alive++;
                    auto floating = [&](int3 c0) {
                        for (int dz = -2; dz <= 2; dz++) for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++)
                            if (solidCell(c0 + int3(dx, dy, dz))) return false;
                        return true;
                    };
                    bool fb = floating(g.WorldToCell(bd.thorax)), fl = floating(a.cell);
                    if (fb)
                    {
                        // liegt sie auf anderen Ameisen? (eine Brust 0,5–2,5 mm darunter, seitlich < 1,5 mm)
                        bool onAnt = false;
                        for (int j = 0; j < w.Ants.Ants.Length() && !onAnt; j++)
                        {
                            if (j == i || !w.Motion.Bodies[j].init || w.Ants.Ants[j].state == AntSim::AntState::Unborn) continue;
                            float3 d = bd.thorax - w.Motion.Bodies[j].thorax;
                            if (d.y > 0.03f && d.y < 0.25f && d.x * d.x + d.z * d.z < 0.15f * 0.15f) onAnt = true;
                        }
                        onAnts += onAnt;
                    }
                    floatBody += fb; floatLogic += fl;
                    if (fb && std::getenv("ANTVIS_DBG") && floatBody <= 5)
                        std::printf("  schwebt: Ameise %d Zustand %d Brust %.2f %.2f %.2f, Zelle %d %d %d\n", i, (int)a.state, bd.thorax.x, bd.thorax.y, bd.thorax.z, a.cell.x, a.cell.y, a.cell.z);
                }
                if (std::getenv("ANTVIS_DBG"))
                {
                    // Gedränge: Abstand Körper–Zelle, Tiere je Zelle und im Umkreis, nur Tiere im Nest bei der Königin
                    std::vector<int> per(w.Soil.Cells.Length(), 0);
                    int3 qc = w.Ants.Ants[0].cell;
                    int nearQ[4] = {0, 0, 0, 0}, wall[4] = {0, 0, 0, 0}, states[16] = {};
                    float off = 0.0f, offMax = 0.0f; int offN = 0, offFar = 0;
                    for (int i = 0; i < w.Ants.Ants.Length(); i++)
                    {
                        const auto& a = w.Ants.Ants[i];
                        const auto& bd = w.Motion.Bodies[i];
                        if (a.state == AntSim::AntState::Unborn || !bd.init) continue;
                        per[(size_t)g.Index(a.cell)]++;
                        states[(int)a.state & 15]++;
                        float dq = m::length(float3((float)(a.cell.x - qc.x), (float)(a.cell.y - qc.y), (float)(a.cell.z - qc.z)));
                        for (int k = 0; k < 4; k++) nearQ[k] += dq <= 5.0f * (float)(k + 1);
                        float d = m::distance(bd.thorax, g.Center(a.cell));
                        off += d; offN++; offMax = std::max(offMax, d); offFar += d > 0.4f;
                    }
                    int hist[8] = {};
                    for (int v : per) if (v > 0) hist[std::min(v, 7)]++;
                    for (int dz = -20; dz <= 20; dz++) for (int dy = -20; dy <= 20; dy++) for (int dx = -20; dx <= 20; dx++)
                    {
                        int3 c = qc + int3(dx, dy, dz);
                        if (!g.InBounds(c) || solidCell(c)) continue;
                        bool at = solidCell(c + int3(1,0,0)) || solidCell(c + int3(-1,0,0)) || solidCell(c + int3(0,1,0)) || solidCell(c + int3(0,-1,0)) || solidCell(c + int3(0,0,1)) || solidCell(c + int3(0,0,-1));
                        float dq = std::sqrt((float)(dx * dx + dy * dy + dz * dz));
                        for (int k = 0; k < 4; k++) wall[k] += at && dq <= 5.0f * (float)(k + 1);
                    }
                    std::printf("  Königin %d %d %d; Tiere/Wandzellen in 5/10/15/20 mm: %d/%d %d/%d %d/%d %d/%d\n", qc.x, qc.y, qc.z, nearQ[0], wall[0], nearQ[1], wall[1], nearQ[2], wall[2], nearQ[3], wall[3]);
                    std::printf("  Abstand Körper-Zelle: Mittel %.2f, größter %.2f cm, über 4 mm: %d; Zellen mit 1/2/3/4/5/6/7+ Tieren: %d %d %d %d %d %d %d; Zustände 0..7: %d %d %d %d %d %d %d %d\n", off / (float)std::max(1, offN), offMax, offFar,
                        hist[1], hist[2], hist[3], hist[4], hist[5], hist[6], hist[7], states[0], states[1], states[2], states[3], states[4], states[5], states[6], states[7]);
                }
                std::printf("Schwebe-Prüfung: %d von %d Körpern ohne Boden in 2 Zellen, davon %d auf anderen Ameisen (logische Zelle: %d)\n", floatBody, alive, onAnts, floatLogic);
            }
            // stecken Brutstücke ineinander, stecken Körper in Brut? (Tiefe = Überlappung der Kugeln/Kapseln)
            {
                const auto& bb = f.broodBalls;
                const int np = (int)bb.size() / AntSim::PartHashJob::BroodBalls;
                int inBrood = 0; float sum = 0.0f, most = 0.0f;
                for (int i = 0; i < np; i++)
                {
                    float deep = 0.0f;
                    for (int j = 0; j < np; j++)
                    {
                        if (i == j) continue;
                        for (int x = 0; x < AntSim::PartHashJob::BroodBalls; x++) for (int y = 0; y < AntSim::PartHashJob::BroodBalls; y++)
                        {
                            const float4 &p = bb[(size_t)(i * AntSim::PartHashJob::BroodBalls + x)], &q = bb[(size_t)(j * AntSim::PartHashJob::BroodBalls + y)];
                            if (p.w <= 0.0f || q.w <= 0.0f) continue;
                            deep = m::max(deep, p.w + q.w - m::distance(float3(p.x, p.y, p.z), float3(q.x, q.y, q.z)));
                        }
                    }
                    inBrood += deep > 0.02f; sum += deep; most = m::max(most, deep);
                }
                int bodiesIn = 0, bodiesAll = 0; float bSum = 0.0f, bMost = 0.0f;
                for (int i = 0; i < w.Ants.Ants.Length(); i++)
                {
                    const auto& bd = w.Motion.Bodies[i];
                    if (w.Ants.Ants[i].state == AntSim::AntState::Unborn || !bd.init) continue;
                    AntSim::BodyPart bp[3];
                    AntSim::BodyParts::Of(bd, w.Ants.Ants[i].state == AntSim::AntState::Queen, bp);
                    float deep = 0.0f, close = 1e9f;
                    for (const float4& q : bb)
                        for (int x = 0; x < 3; x++)
                        {
                            float3 pa, pb;
                            const float3 c(q.x, q.y, q.z);
                            const float d = AntSim::BodyParts::SegmentDistance(bp[x].a, bp[x].b, c, c, pa, pb) - bp[x].r - q.w;
                            deep = m::max(deep, -d); close = m::min(close, d);
                        }
                    if (close > 0.1f) continue;
                    bodiesAll++; bodiesIn += deep > 0.02f; bSum += deep; bMost = m::max(bMost, deep);
                }
                if (std::getenv("ANTVIS_DBG"))
                {
                    // Platz für die Brut: Rauminhalt der Stücke gegen freie Zellen, die vom Platz aus zu erreichen sind
                    float need = 0.0f; std::vector<int3> homes; int stages[4] = {}, homeCells = 0;
                    std::unordered_map<int, int> seenCell;
                    for (const auto& r : f.broodRest)
                    {
                        if (!r.seen) continue;
                        stages[r.stage & 3]++;
                        need += r.stage == AntSim::Brood::Egg ? 0.24f * r.len * r.len * r.len : r.stage == AntSim::Brood::Larva ? 0.17f * r.len * r.len * r.len : 0.10f * r.len * r.len * r.len;
                        int3 c = g.WorldToCell(r.home);
                        if (!seenCell[g.Index(c)]++) { homes.push_back(c); homeCells++; }
                    }
                    std::unordered_map<int, float> dist; std::vector<int3> open = homes;
                    for (const int3& c : homes) dist[g.Index(c)] = 0.0f;
                    for (size_t i = 0; i < open.size(); i++)
                    {
                        const int3 c = open[i]; const float at = dist[g.Index(c)];
                        if (at > 1.2f) continue;
                        const int3 step[6] = { int3(1, 0, 0), int3(-1, 0, 0), int3(0, 1, 0), int3(0, -1, 0), int3(0, 0, 1), int3(0, 0, -1) };
                        for (const int3& s : step)
                        {
                            const int3 nb = c + s;
                            if (!g.InBounds(nb) || dist.count(g.Index(nb)) || XRayHullSolid(w, g.Center(nb))) continue;
                            dist[g.Index(nb)] = at + g.cell; open.push_back(nb);
                        }
                    }
                    int within[4] = {};
                    for (const auto& e : dist) for (int q = 0; q < 4; q++) within[q] += e.second <= 0.3f * (q + 1) + 1e-4f;
                    const float v = g.cell * g.cell * g.cell;
                    std::printf("Platz: %d Eier, %d Larven, %d Kokons in %d Zellen, %.3f cm³; frei bis 0,3/0,6/0,9/1,2 cm: %.3f %.3f %.3f %.3f cm³\n", stages[1], stages[2], stages[3], homeCells, need,
                        within[0] * v, within[1] * v, within[2] * v, within[3] * v);
                }
                // liegt ein Stück hinter der Wand oder weit weg von seiner Zelle?
                int lost = 0;
                for (const auto& r : f.broodRest)
                {
                    if (!r.seen) continue;
                    const float3 d = r.pos - r.home;
                    int wall = 0;
                    for (int q = 1; q <= 10; q++) wall += XRayHullSolid(w, r.home + d * (q / 10.0f));
                    const bool homeBad = XRayHullSolid(w, r.home), posBad = XRayHullSolid(w, r.pos);
                    if (!posBad && wall == 0) continue;
                    lost++;
                    if (std::getenv("ANTVIS_DBG")) std::printf("  Stück Stadium %d: Länge %.2f, %.2f cm vom Platz, Platz in Wand %d, Lage in Wand %d, Weg in Wand %d/10, Höhe %.2f (Oberfläche %.2f)\n", r.stage, r.len, m::length(d), homeBad, posBad, wall, r.pos.y, w.Soil.SoilTop);
                }
                // wie weit ragen Larven und Kokons in die sichtbare Kammerwand (dort schneidet die Erde sie gerade ab)?
                {
                    const int K = AntSim::PartHashJob::BroodBalls;
                    int over = 0; float sumW = 0.0f, mostW = 0.0f;
                    const int nw = (int)f.broodBalls.size() / K;
                    for (int i = 0; i < nw; i++)
                    {
                        float deep = 0.0f;
                        for (int k = 0; k < K; k++)
                        {
                            const float4& b = f.broodBalls[(size_t)(i * K + k)];
                            if (b.w <= 0.0f) continue;
                            for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) for (int z = -1; z <= 1; z++)
                            {
                                if (!x && !y && !z) continue;
                                const float3 v = m::normalizesafe(float3((float)x, (float)y, (float)z), float3(0, 1, 0));
                                for (float t = 0.0f; t < b.w - deep; t += 0.005f)
                                    if (XRayHullSolid(w, float3(b.x, b.y, b.z) + v * t)) { deep = b.w - t; break; }
                            }
                        }
                        over += deep > 0.03f; sumW += deep; mostW = m::max(mostW, deep);
                    }
                    std::printf("Wand-Prüfung: %d von %d Larven/Kokons ragen über 0,3 mm in die Kammerwand (Mittel %.2f, höchstens %.2f mm)\n", over, nw, nw ? sumW / nw * 10.0f : 0.0f, mostW * 10.0f);
                }
                std::printf("Lage-Prüfung: %d Stück Brut in der Wand oder hinter ihr\n", lost);
                std::printf("Gedränge-Prüfung: %d von %d Larven/Kokons stecken über 0,2 mm in anderen (Mittel %.2f, höchstens %.2f mm); %d von %d Ameisen bei der Brut stecken in ihr (Mittel %.2f, höchstens %.2f mm)\n",
                    inBrood, np, np ? sum / np * 10.0f : 0.0f, most * 10.0f, bodiesIn, bodiesAll, bodiesAll ? bSum / bodiesAll * 10.0f : 0.0f, bMost * 10.0f);
            }
            // laufen Beine und Fühler durch liegende Larven und Kokons?
            {
                int limbs = 0, through = 0; float deepest = 0.0f;
                for (Part lp : { Part::Femur, Part::Tibia, Part::Tarsus, Part::Scape, Part::Funiculus })
                    for (const Inst& li : f.list[(int)lp])
                    {
                        limbs++;
                        float deep = 0.0f;
                        for (int q = 0; q <= 6; q++)
                        {
                            const float3 at = li.pos + li.fwd * (li.scale.z * (q / 6.0f));
                            for (const float4& bb : f.broodBalls) deep = m::max(deep, bb.w - m::length(at - float3(bb.x, bb.y, bb.z)));
                        }
                        if (deep > 0.01f) { through++; if (std::getenv("ANTVIS_DBG"))
                        {
                            float e0 = 0.0f, e1 = 0.0f;
                            for (const float4& bb : f.broodBalls)
                            {
                                e0 = m::max(e0, bb.w - m::length(li.pos - float3(bb.x, bb.y, bb.z)));
                                e1 = m::max(e1, bb.w - m::length(li.pos + li.fwd * li.scale.z - float3(bb.x, bb.y, bb.z)));
                            }
                            std::printf("  %s %.2f mm, Anfang %.2f, Ende %.2f, Tier %08x, Zustand %d\n", PartName(lp), deep * 10.0f, e0 * 10.0f, e1 * 10.0f, (uint32_t)(li.key >> 16), (int)((li.key >> 16 & 0xFFFFFF) < (uint64_t)w.Ants.Ants.Length() ? w.Ants.Ants[(int)(li.key >> 16 & 0xFFFFFF)].state : 255));
                        } }
                        deepest = m::max(deepest, deep);
                    }
                int crossing = 0, all = 0; float worst = 0.0f;
                for (Part lp : { Part::Femur, Part::Tibia, Part::Tarsus, Part::Scape, Part::Funiculus })
                    for (const Inst& li : f.list[(int)lp])
                    {
                        const unsigned own = (unsigned)((li.key >> 16) & 0xFFFFFFu);
                        float deep = 0.0f;
                        for (size_t k = 0; k < f.antOf.size(); k++)
                        {
                            const float4& c = f.antAt[k];
                            if (f.antOf[k] == own || m::length(li.pos - float3(c.x, c.y, c.z)) > c.w + li.scale.z) continue;
                            for (int b = 0; b < PoseFrame::AntBalls; b++)
                            {
                                const float4& bb = f.antBalls[k * PoseFrame::AntBalls + b];
                                for (int q = 1; q <= 6; q++) deep = m::max(deep, bb.w - m::length(li.pos + li.fwd * (li.scale.z * (q / 6.0f)) - float3(bb.x, bb.y, bb.z)));
                            }
                        }
                        all++; crossing += deep > 0.01f; worst = m::max(worst, deep);
                    }
                int feelers = 0, inWall = 0;
                for (const Inst& li : f.list[(int)Part::Funiculus])
                {
                    feelers++;
                    bool hit = false;
                    for (float t : { 0.0f, 0.35f, 0.7f })
                    {
                        const int3 c = g.WorldToCell(li.pos + li.fwd * (li.scale.z * t));
                        hit = hit || (g.InBounds(c) && c.y < w.Soil.InitialHeight[c.x + g.size.x * c.z] && w.Soil.Cells[g.Index(c)] != AntSim::CellType::Air);
                    }
                    inWall += hit;
                }
                std::printf("Fühler-Prüfung: %d von %d Fühlern stecken mit der Mitte in der Erdwand; %d Kotflecken gezeichnet\n", inWall, feelers, (int)f.list[(int)Part::Feces].size());
                std::printf("Nachbar-Prüfung: %d von %d Gliedern laufen tiefer als 0,1 mm durch den Körper einer anderen Ameise, höchstens %.2f mm\n", crossing, all, worst * 10.0f);
                std::printf("Glieder-Prüfung: %d von %d Gliedern naher Ameisen laufen tiefer als 0,1 mm durch Brut, höchstens %.2f mm\n", through, limbs, deepest * 10.0f);
            }
            std::printf("Brut-Prüfung (Röntgen-Hülle): %d von %d Eier/Larven/Kokons/Königin-Hinterleib ragen heraus\n", poking, checked);
        }
        std::printf("Bild: %d nah, %d mittel, %d fern, %d Brut, %d Instanzen; Ziel %d Ameisen in 8 mm\n", f.antsNear, f.antsMid, f.antsFar, f.brood, f.Total(), bestN);

        // Sand-Oberfläche aller Chunks (Surface Nets wie im Terrarium); die Scheibe vorne bleibt offen
        std::vector<float3> sp, sn;
        std::vector<uint32_t> si;
        std::vector<float> sw;
        AntSim::NativeArray<float3> V, N;
        AntSim::NativeArray<AntSim::float2> UV, WET;
        AntSim::NativeArray<int> I, C, VM;
        AntSim::NativeArray<float> D;
        V.Allocate(AntSim::SurfaceNetsJob::MaxVertices()); N.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
        UV.Allocate(AntSim::SurfaceNetsJob::MaxVertices()); WET.Allocate(AntSim::SurfaceNetsJob::MaxVertices());
        VM.Allocate(AntSim::SurfaceNetsJob::MaxVertices()); I.Allocate(AntSim::SurfaceNetsJob::MaxIndices());
        C.Allocate(1 + 2 * AntSim::SurfaceNetsJob::Submeshes); D.Allocate(AntSim::SurfaceNetsJob::MaxDensity());
        for (int cz = 0; cz < g.chunks.z; cz++)
            for (int cy = 0; cy < g.chunks.y; cy++)
                for (int cx = 0; cx < g.chunks.x; cx++)
                {
                    AntSim::SurfaceNetsJob job;
                    job.grid = g; job.cut = cut; job.chunk = int3(cx, cy, cz); job.textureTile = 1.5f;
                    job.cells = w.Soil.Cells; job.moisture = w.Soil.Moisture;
                    job.vertices = V; job.normals = N; job.uvs = UV; job.wetness = WET; job.indices = I;
                    job.vertexMap = VM; job.density = D; job.counts = C;
                    job.Execute();
                    int vc = C[0], ic = 0;
                    for (int s = 0; s < AntSim::SurfaceNetsJob::Submeshes; s++) ic = std::max(ic, C[1 + s] + C[7 + s]);
                    uint32_t base = (uint32_t)sp.size();
                    for (int k = 0; k < vc; k++) { sp.push_back(V[k]); sn.push_back(N[k]); sw.push_back(WET[k].x); }
                    for (int k = 0; k < ic; k++) si.push_back(base + (uint32_t)I[k]);
                }
        V.Dispose(); N.Dispose(); UV.Dispose(); WET.Dispose(); VM.Dispose(); I.Dispose(); C.Dispose(); D.Dispose();
        {
            // Kotflecken: Abstand der Mitte zur gezeichneten Sandfläche
            int n = 0, off = 0; float worst = 0.0f;
            for (const auto& sf : f.spotFit)
            {
                if (sf.key < 0 || !sf.ok) continue;
                float gap = 1e9f; float3 bp(0, 0, 0);
                for (size_t k = 0; k + 2 < si.size(); k += 3)
                {
                    const float3 A = sp[si[k]], Q1 = sp[si[k + 1]], Q2 = sp[si[k + 2]];
                    if (AntSim::math::lengthsq(A - sf.pos) > 0.36f) continue;
                    for (int u = 0; u <= 6; u++)
                        for (int t = 0; u + t <= 6; t++)
                        {
                            const float3 q = A + (Q1 - A) * (u / 6.0f) + (Q2 - A) * (t / 6.0f);
                            const float d = AntSim::math::distance(q, sf.pos);
                            if (d < gap) { gap = d; bp = q; }
                        }
                }
                n++; off += gap > 0.03f; worst = std::max(worst, gap);
                if (std::getenv("ANTVIS_DBG")) std::printf("  Fleck %.2f %.2f %.2f (Scheibe %.2f) up %.2f %.2f %.2f Abstand %.3f cm, Sand unter %.3f\n", sf.pos.x, sf.pos.y, sf.pos.z, sf.pos.z - g.origin.z, sf.up.x, sf.up.y, sf.up.z, gap, sf.pos.y - bp.y);
            }
            std::printf("Flecken-Prüfung: %d Kotflecken, %d mehr als 0,3 mm neben der Sandfläche (größter Abstand %.2f mm)\n", n, off, worst * 10.0f);
        }

        shoot(); // die Prüfungen oben lassen die Kolonie weiterlaufen
        if (fotoAnt >= 0) { BuildFrame(f, w, rig, cut, cam, ps); ClearSight(f, cam, fotoAnt, target, motif.clear); }
        std::vector<View> v = {
            { "scheibe", cam, target, fotoFov, 1600, 1000 },
            { "scheibe_nah", o.place.empty() ? target + float3(0.05f, 0.12f, -1.1f) : m::lerp(target, cam, 0.42f), target, 35.0f, 1600, 1000 },
            { "terrarium", float3(0.0f, g.size.y * g.cell * 0.55f, g.origin.z - 26.0f), float3(0.0f, g.size.y * g.cell * 0.4f, 0.0f), 40.0f, 1600, 1100 },
        };
        if (!o.place.empty()) // aus Spielentfernung, dazu --detail-dist 0.1, damit alle als ganze Ameisen gezeichnet werden
            for (const float far : { 25.0f, 45.0f })
                v.push_back({ far < 30.0f ? "fern25" : "fern45", target + m::normalizesafe(cam - target, float3(0, 1, 0)) * far, target, 23.1f, 1920, 1080 });
        if (o.beetle && w.Habitat.LadybirdBody.init)
        {
            const auto& lb = w.Habitat.LadybirdBody;
            const float3 c = lb.feet + lb.up * 0.12f, sd = AntSim::math::normalizesafe(AntSim::math::cross(lb.up, lb.fwd), float3(1, 0, 0));
            v.push_back({ "marienkaefer", c + lb.up * 1.1f + sd * 1.3f + lb.fwd * 0.6f, c, 38.0f, 1400, 1000 });
            v.push_back({ "marienkaefer_seite", c + sd * 1.6f + lb.up * 0.1f, c, 38.0f, 1400, 1000 });
        }
        if (w.Year.On) v.push_back({ "gefluegelte", sexualAt + float3(0.3f, 0.35f, -1.1f), sexualAt + float3(0.3f, 0.0f, 0.0f), 38.0f, 1400, 1000 });
        // Umgebung (Paket H): Blattläuse an der Pflanze, Beute auf dem Teller
        {
            float3 sum(0, 0, 0); int na = 0;
            for (int k = 0; k < w.Habitat.Aphids.Length(); k++)
                if (w.Habitat.Aphids[k].alive) { sum = sum + g.Center(w.Habitat.Aphids[k].cell); na++; }
            int np = 0; float3 pp(0, 0, 0);
            for (int k = 0; k < w.Habitat.PreyItems.Length(); k++)
                if (w.Habitat.PreyItems[k].mg > 0.0f) { if (np == 0) pp = w.Habitat.Insects[k].init ? w.Habitat.Insects[k].feet : g.Center(w.Habitat.PreyItems[k].cell); np++; }
            std::printf("Umgebung: %d Blattläuse, %d Beutestücke, %d Dinge gezeichnet\n", na, np, f.things);
            if (na > 0)
            {
                float3 c = sum / (float)na;
                v.push_back({ "pflanze", c + float3(0.6f, 0.5f, -2.2f), c, 38.0f, 1400, 1000 });
                v.push_back({ "pflanze_nah", c + float3(0.2f, 0.15f, -0.8f), c, 35.0f, 1400, 1000 });
            }
            if (w.Habitat.On)
            {
                const float3 at = w.Habitat.Item(AntSim::HabitatItem::Plant).pos;
                const float3 c = g.Center(int3((int)at.x, (int)at.y + 5, (int)at.z));
                std::printf("Erdmantel: %.0f %% fertig\n", 100.0f * w.Habitat.MantleShare(w.Soil, false));
                v.push_back({ "erdmantel", c + float3(-1.1f, 1.0f, -2.4f), c, 38.0f, 1400, 1000 });
                v.push_back({ "erdmantel_oben", c + float3(0.5f, 2.2f, -1.0f), c, 38.0f, 1400, 1000 });
            }
            {
                // Dächer: Stelle mit den meisten Dachzellen (Erde über Luft, über dem alten Boden) in 12 mm Umkreis
                std::vector<int3> roof;
                for (int z = 0; z < g.size.z; z++) for (int x = 0; x < g.size.x; x++)
                    for (int y = w.Soil.InitialHeight[x + z * g.size.x] + 1; y < g.size.y - 1; y++)
                        if (w.Soil.Cells[g.Index(int3(x, y, z))] == AntSim::CellType::Soil && w.Soil.IsAir(int3(x, y - 1, z))) roof.push_back(int3(x, y, z));
                size_t most = 0; int3 at(0, 0, 0);
                for (const int3& a : roof)
                {
                    size_t n = 0;
                    for (const int3& b : roof) { const int3 d = a - b; if (d.x * d.x + d.y * d.y + d.z * d.z <= 144) n++; }
                    if (n > most) { most = n; at = a; }
                }
                std::printf("Dächer: %d Zellen, dichteste Stelle %d bei %d/%d/%d\n", (int)roof.size(), (int)most, at.x, at.y, at.z);
                if (most > 0)
                {
                    const float3 c = g.Center(at);
                    v.push_back({ "dach", c + float3(0.9f, 0.7f, -2.2f), c, 38.0f, 1400, 1000 });
                    v.push_back({ "dach_flach", c + float3(-1.6f, 0.25f, -1.4f), c, 38.0f, 1400, 1000 });
                }
            }
            // Hygiene (Paket K): Toilettenecke und Abfall
            for (int k = 0; k < w.Hygiene.Spots.Length(); k++)
                if (w.Hygiene.Spots[k].w > 0.0f)
                {
                    AntSim::float4 spot = w.Hygiene.Spots[k];
                    float3 c = g.Center(int3((int)spot.x, (int)spot.y, (int)spot.z));
                    v.push_back({ "toilette", c + float3(0.15f, 0.35f, -0.9f), c, 38.0f, 1400, 1000 });
                    break;
                }
            int nw = 0;
            for (int k = 0; k < w.Hygiene.Waste.Length(); k++)
                if (w.Hygiene.Waste[k].kind != AntSim::WasteItem::None && w.Hygiene.Waste[k].carrier == 0)
                {
                    if (nw++ == 0) { float3 c = g.Center(w.Hygiene.Waste[k].cell); v.push_back({ "abfall", c + float3(0.15f, 0.35f, -0.9f), c, 38.0f, 1400, 1000 }); }
                }
            std::printf("Hygiene: %d Abfall liegend\n", nw);
            // Insekten-Prüfung: Fußpunkt gegen die sichtbare Oberfläche senkrecht darunter (cm, + = schwebt, − = steckt im Boden)
            for (int k = 0; k < w.Habitat.PreyItems.Length(); k++)
            {
                const AntSim::Prey& q = w.Habitat.PreyItems[k];
                if (q.mg <= 0.0f || q.state == AntSim::PreyState::Air) continue;
                float3 ft = w.Habitat.Insects[k].feet; float top = -1e9f;
                for (size_t t = 0; t + 2 < si.size(); t += 3)
                {
                    float3 P0 = sp[si[t]], P1 = sp[si[t + 1]], P2 = sp[si[t + 2]];
                    float d = (P1.z - P2.z) * (P0.x - P2.x) + (P2.x - P1.x) * (P0.z - P2.z);
                    if (std::fabs(d) < 1e-9f) continue;
                    float u = ((P1.z - P2.z) * (ft.x - P2.x) + (P2.x - P1.x) * (ft.z - P2.z)) / d, v2 = ((P2.z - P0.z) * (ft.x - P2.x) + (P0.x - P2.x) * (ft.z - P2.z)) / d;
                    if (u < 0 || v2 < 0 || u + v2 > 1) continue;
                    top = m::max(top, u * P0.y + v2 * P1.y + (1 - u - v2) * P2.y);
                }
                float3 nn; float sd = w.Motion.Sdf.Distance(ft, nn);
                std::printf("Insekt %d: Art %d Zustand %d bei %.1f/%.1f/%.1f, Fuß über Boden %.3f cm (Abstandsfeld %.3f, Sim-Höhe %.3f)\n", k, q.kind, q.state, q.pos.x, q.pos.y, q.pos.z, ft.y - top, sd, g.origin.y + q.pos.y * g.cell - top);
            }
            if (np > 0) v.push_back({ "teller", pp + float3(0.25f, 0.45f, -0.6f), pp, 38.0f, 1400, 1000 });
        }
        Save(o.out, f, v, &sp, &sn, &si, &sw);
        w.Dispose();
        return 0;
    }

    /// Findet Unreal zu jeder laufenden Ameise ihre Lage im letzten Bild? Wenn nicht, gilt sie als stehend, und die
    /// Kantenglättung (TSR) löst sie halb durchsichtig auf (PC-Runde 22). Kamera 25 cm vor dem Eingang, Tempo 1.
    int Smear(const Opt& o)
    {
        AntSim::SoilSettings soil;
        AntSim::AntSettings antS;
        AntSim::MotionSettings mot;
        antS.startWorkers = o.ants > 0 ? o.ants : 300;
        AntSim::SimWorld w;
        w.Init(&soil, &antS, o.seed, &mot);
        w.Step(20 * 600);
        AntSim::AntRigSystem rig;
        rig.Ensure(w.Ants.Ants.Length());
        PoseFrame f;
        PoseSettings ps;
        AntSim::CutInfo cut;
        const AntSim::GridInfo& g = w.Soil.Grid;
        const float3 cam(g.origin.x + g.size.x * g.cell * 0.5f, g.origin.y + g.size.y * g.cell + 12.0f, g.origin.z - 10.0f);
        SlotMemory slots[(int)Part::Count];
        WholeMemory whole;
        std::vector<int> was;
        long run = 0, lostPart = 0, lostWhole = 0, jump = 0;
        double way = 0.0;
        std::vector<float3> last, now;
        for (int fr = 0; fr < 1800; fr++)
        {
            if (fr % 3 == 0) w.Step(1);
            w.Motion.ScheduleBodies(1.0f / 60.0f, &w.Ants, &w.Soil);
            rig.Ensure(w.Ants.Ants.Length());
            SelectDetail(w, rig, cam, mot.detailDistance, 0);
            rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
            BuildFrame(f, w, rig, cut, cam, ps);
            whole.Match(f);
            now.assign((size_t)whole.Count(), float3(0.0f));
            for (int p = 0; p < (int)Part::Count; p++)
            {
                if (!IsWholeAnt((Part)p)) continue;
                slots[p].Match(f.list[p], was);
                for (int i = 0; i < (int)f.list[p].size(); i++)
                {
                    now[(size_t)whole.Index((Part)p, i)] = f.list[p][(size_t)i].pos;
                    if (fr == 0 || p < (int)Part::FarWalk0 || p > (int)Part::FarWalk7) continue;
                    run++;
                    if (was[(size_t)i] < 0) lostPart++;
                    const int j = whole.WasAt((Part)p, i);
                    if (j < 0) lostWhole++;
                    else
                    {
                        const double d = AntSim::math::length(f.list[p][(size_t)i].pos - last[(size_t)j]);
                        way = std::max(way, d);
                        if (d > 0.15) jump++;
                    }
                }
            }
            last.swap(now);
        }
        std::printf("Läuferinnen in der mittleren Form: %ld Bilder; alte Lage fehlt je Form gesucht %.1f %%, gemeinsam gesucht %.2f %%; weitester Weg in einem Bild %.2f mm, über 1,5 mm: %ld\n",
                    run, 100.0 * lostPart / std::max(run, 1L), 100.0 * lostWhole / std::max(run, 1L), way * 10.0, jump);
        w.Dispose();
        return lostWhole * 100 > run ? 1 : 0;
    }

    int Bench(const Opt& o)
    {
        AntSim::SoilSettings soil;
        AntSim::AntSettings antS;
        AntSim::MotionSettings mot;
        antS.antCount = o.ants > 0 ? o.ants : 2000;
        antS.colonyGrows = false;
        AntSim::SimWorld w;
        w.Init(&soil, &antS, 1, &mot);
        w.Step(400);
        AntSim::AntRigSystem rig;
        rig.Ensure(w.Ants.Ants.Length());
        PoseFrame f;
        PoseSettings ps; if (const char* sc = std::getenv("ANTVIS_SCAN")) ps.scanForm = sc[0] != '0'; // ANTVIS_SCAN=0: alter Kopf von Hand
        AntSim::CutInfo cut;
        const AntSim::GridInfo& g = w.Soil.Grid;
        float3 cam(0, g.size.y * g.cell * 0.5f, g.origin.z - 8.0f);
        double tBody = 0, tSel = 0, tRig = 0, tPose = 0, tSlot = 0;
        SlotMemory slots[(int)Part::Count];
        std::unordered_map<uint64_t, int> before[(int)Part::Count]; // Gegenprobe
        std::vector<int> was;
        int slotWrong = 0, slotTwice = 0;
        const int frames = 120;
        for (int fr = 0; fr < frames; fr++)
        {
            if (fr % 2 == 0) w.Step(1);
            auto a = std::chrono::steady_clock::now();
            w.Motion.CollideFocus = cam; w.Motion.CollideRadius = 12.0f;
            w.Motion.ScheduleBodies(1.0f / 60.0f, &w.Ants, &w.Soil);
            auto b = std::chrono::steady_clock::now();
            SelectDetail(w, rig, cam, o.detailDist > 0.0f ? o.detailDist : mot.detailDistance, o.maxDetailed);
            auto c = std::chrono::steady_clock::now();
            rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
            auto d = std::chrono::steady_clock::now();
            BuildFrame(f, w, rig, cut, cam, ps);
            ShareBrood(f, w);
            auto e = std::chrono::steady_clock::now();
            tBody += std::chrono::duration<double, std::milli>(b - a).count();
            tSel += std::chrono::duration<double, std::milli>(c - b).count();
            tRig += std::chrono::duration<double, std::milli>(d - c).count();
            tPose += std::chrono::duration<double, std::milli>(e - d).count();
            for (int p = 0; p < (int)Part::Count; p++)
            {
                auto s0 = std::chrono::steady_clock::now();
                slots[p].Match(f.list[p], was);
                tSlot += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - s0).count();
                for (size_t i = 0; i < was.size(); i++)
                {
                    auto it = before[p].find(f.list[p][i].key);
                    if (was[i] != (it == before[p].end() ? -1 : it->second)) slotWrong++;
                }
                before[p].clear();
                for (size_t i = 0; i < was.size(); i++)
                    if (!before[p].emplace(f.list[p][i].key, (int)i).second)
                        { slotTwice++; if (std::getenv("ANTVIS_DBG") && fr == 1) std::printf("doppelt %s %llx\n", PartName((Part)p), (unsigned long long)f.list[p][i].key); }
            }
        }
        int alive = 0;
        for (int i = 0; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntSim::AntState::Unborn) alive++;
        std::printf("%d Ameisen (%d lebend): je Bild Körper %.2f ms, Detail-Auswahl %.2f ms, Beine %.2f ms, Instanzen %.2f ms; %d Instanzen (%d nah, %d mittel, %d fern)\n",
                    w.Ants.Ants.Length(), alive, tBody / frames, tSel / frames, tRig / frames, tPose / frames, f.Total(), f.antsNear, f.antsMid, f.antsFar);
        std::printf("Plätze wiederfinden %.3f ms je Bild, %d falsch, %d Schlüssel doppelt\n", tSlot / frames, slotWrong, slotTwice);
        w.Dispose();
        return 0;
    }

    int Stats()
    {
        int total = 0;
        for (int p = 0; p < (int)Part::Count; p++)
        {
            MeshData a = BuildPart((Part)p, 0);
            float3 lo, hi;
            a.Bounds(lo, hi);
            std::printf("%-20s %6d Dreiecke %6d Ecken  Größe %.3f x %.3f x %.3f\n", PartName((Part)p), a.Triangles(), a.Vertices(), hi.x - lo.x, hi.y - lo.y, hi.z - lo.z);
            total += a.Triangles();
        }
        std::printf("zusammen %d Dreiecke\n", total);
        return 0;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2) { std::fprintf(stderr, "antvis studio|colony|bench|wischer|stats ...\n"); return 2; }
    std::string cmd = argv[1];
    if (cmd == "studio") return Studio(argc > 2 ? argv[2] : "out/studio");
    if (cmd == "colony") { Opt o = Parse(argc, argv, 2); if (o.out.empty()) o.out = "out/colony"; return Colony(o); }
    if (cmd == "wischer") return Smear(Parse(argc, argv, 2));
    if (cmd == "bench") return Bench(Parse(argc, argv, 2));
    if (cmd == "stats") return Stats();
    std::fprintf(stderr, "Unbekannter Befehl %s\n", cmd.c_str());
    return 2;
}
