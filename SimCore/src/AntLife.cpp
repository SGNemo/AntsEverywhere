// Leben im Körper: feine Bewegungen, die auf die fertige Körperlage gelegt werden (nur Darstellung). Laufen: der Körper
// schwankt über das stehende Dreibein, wippt je Tritt und der Hinterleib schwingt nach. Stehen: Gewicht verlagern, Kopf
// suchend bewegen. Jede Ameise hat ihr eigenes Temperament; Schlafende liegen still und zucken nur selten.
// Alles folgt aus Nummer und Zeit (kein Zufallsgenerator der Simulation), die Simulation merkt davon nichts.
#include "antsim/AntMotion.h"
#include "antsim/TaskAlloc.h"

namespace AntSim
{
    float AntLife::Hash01(uint a, uint b)
    {
        uint h = a * 374761393u + b * 668265263u + 1274126177u;
        h = (h ^ (h >> 13)) * 1274126177u;
        h ^= h >> 16;
        return (float)(h & 0xFFFFFFu) / 16777216.0f;
    }

    float AntLife::Drift(float t, uint key)
    {
        t += 977.0f * Hash01(key, 0x51u);
        const float f = math::floor(t), x = t - f;
        const uint k = (uint)(int)f;
        const float u = x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
        return math::lerp(Hash01(k, key), Hash01(k + 1u, key), u) * 2.0f - 1.0f;
    }

    float AntLife::Vigor(int i, float time)
    {
        // Temperament (bleibt) mal Laune (wechselt über etwa 8 s)
        return (0.75f + 0.5f * Hash01((uint)i, 11u)) * (1.0f + 0.45f * Drift(time * 0.12f, (uint)i * 64u + 7u));
    }

    void BodyLifeJob::Execute(int i)
    {
        AntBody& b = bodies[i];
        if (ants[i].state == AntState::Unborn || b.init == 0) return;
        const float s = b.scale > 0.0f ? b.scale : 1.0f;
        const uint key = (uint)i * 64u;
        const bool queen = ants[i].state == AntState::Queen;
        const bool asleep = tasks.IsCreated() && i < tasks.Length() && tasks[i].asleep != 0;
        const bool social = b.act != FoodRole::None;
        const float go = math::saturate(b.speed / (0.5f * s));

        // Wach oder schlafend, langsam wechselnd
        const float calmTo = asleep ? 0.0f : 1.0f;
        b.awake += (calmTo - b.awake) * (1.0f - math::exp(-1.5f * dt));
        if (focus.w > 0.0f && math::distancesq(b.thorax, focus.xyz()) > focus.w * focus.w) return;
        const float vigor = AntLife::Vigor(i, time);
        const float idle = (1.0f - go) * (0.06f + 0.94f * b.awake) * vigor * (social ? 0.4f : 1.0f) * (queen ? 0.6f : 1.0f);

        const float3 up = b.up;
        const float3 fwd = math::normalizesafe(b.thorax - b.gaster, b.heading);
        const float3 side = math::normalizesafe(math::cross(up, fwd), float3(1, 0, 0));
        const float step = b.gaitPhase * 6.2831853f;
        // Laufen: zur Seite des tragenden Dreibeins, dazu zweimal je Schritt auf und ab
        const float sway = 0.0045f * go * math::sin(step), bob = 0.0025f * go * math::sin(2.0f * step + 0.5f);
        // Stehen: Gewicht wandert langsam über den Füßen
        const float leanX = 0.0055f * idle * AntLife::Drift(time * 0.55f, key + 1u);
        const float leanY = 0.0035f * idle * AntLife::Drift(time * 0.45f, key + 2u);
        const float leanZ = 0.0055f * idle * AntLife::Drift(time * 0.5f, key + 3u);
        b.swayT = (side * (sway + leanX) + up * (bob + leanY) + fwd * leanZ) * s;

        // Kopf: sucht beim Stehen, wittert beim Laufen leicht hin und her
        const float look = (0.35f * go + idle) * (social ? 0.3f : 1.0f);
        b.swayH = b.swayT + (side * (0.018f * look * AntLife::Drift(time * 0.9f, key + 4u) - 0.5f * sway)
                  + up * (0.009f * look * AntLife::Drift(time * 0.8f, key + 5u))) * s;
        // Hinterleib schwingt dem Schritt nach und hebt und senkt sich im Stehen
        b.swayG = b.swayT + (side * (0.008f * go * math::sin(step - 0.9f) - sway + 0.009f * idle * AntLife::Drift(time * 0.5f, key + 6u))
                  + up * (0.007f * math::max(idle, 0.4f * go) * AntLife::Drift(time * 0.7f, key + 8u))) * s;

        b.upBase = b.up;
        b.up = math::normalizesafe(b.up + side * (0.045f * go * math::sin(step + 0.6f) + 0.05f * idle * AntLife::Drift(time * 0.4f, key + 9u)), b.up);
        b.thorax += b.swayT;
        b.head += b.swayH;
        b.gaster += b.swayG;
        b.swayed = 1;
    }

    void BodyLifeJob::Remove(AntBody& b)
    {
        if (b.swayed == 0) return;
        b.thorax -= b.swayT;
        b.head -= b.swayH;
        b.gaster -= b.swayG;
        b.up = b.upBase;
        b.swayT = b.swayH = b.swayG = float3::zero();
        b.swayed = 0;
    }
}
