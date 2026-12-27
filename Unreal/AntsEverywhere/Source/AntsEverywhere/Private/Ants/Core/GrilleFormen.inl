    // ---- Junges Heimchen (Acheta domesticus), eingebunden in AntMeshKit.cpp. Körper Länge 1, Kopf vorne (+z). Beinteile und Fühler haben die
    // wahre Dicke bei Länge 1 und werden gleichmäßig vergrößert (InsectPose.cpp). Maske: R dunkle Zeichnung, G Auge, B Borste.

    static float MK_Noise3(float3 p)
    {
        const float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
        auto h = [&](int i, int j, int k) { return MK_Hash01((uint32_t)((int)fx + i) * 73856093u ^ (uint32_t)((int)fy + j) * 19349663u, (uint32_t)((int)fz + k) * 83492791u); };
        auto s = [](float t) { return t * t * (3.0f - 2.0f * t); };
        const float x = s(p.x - fx), y = s(p.y - fy), z = s(p.z - fz);
        return m::lerp(m::lerp(m::lerp(h(0, 0, 0), h(1, 0, 0), x), m::lerp(h(0, 1, 0), h(1, 1, 0), x), y),
                       m::lerp(m::lerp(h(0, 0, 1), h(1, 0, 1), x), m::lerp(h(0, 1, 1), h(1, 1, 1), x), y), z);
    }
    /// Unregelmäßig gesprenkelt, 0..1; dichte = Flecken je Längeneinheit
    static float MK_Sprenkel(float3 p, float dichte)
    {
        return MK_Smooth(0.42f, 0.66f, 0.62f * MK_Noise3(p * dichte) + 0.38f * MK_Noise3(p * (2.3f * dichte) + float3(7.0f, 3.0f, 1.0f)));
    }
    static float4 MK_Dunkel(float r) { return MK_Mask(m::saturate(r), 0, 0, 0); }

    /// Rohr mit eigener Farbe je Punkt: Mitte und Halbmesser (seitlich, hoch) nach t, Achse ungefähr +z
    template <class FMitte, class FRad, class FFarbe>
    static void MK_Glied(MeshData& md, int rings, int segs, FMitte mitte, FRad rad, FFarbe farbe)
    {
        MK_Grid(md, rings, segs, [&](float t, float a) { const float3 c = mitte(t); const float2 r = rad(t); return float3(c.x + r.x * std::cos(a), c.y + r.y * std::sin(a), c.z); },
            [&](float t, float a, float3 p) { return MK_Dunkel(farbe(t, a, p)); });
    }

    static void MK_CricketBodyShape(MeshData& md, int detail)
    {
        const bool nah = detail == 0;
        const int segs = nah ? 64 : 12;
        // Kopf: Kugel mit flacher, nach unten vorne geneigter Stirn
        auto kopf = [](float t, float a)
        {
            const float z = -1.0f + 2.0f * t, r = std::sqrt(m::max(0.0f, 1.0f - z * z)), c = std::cos(a), s = std::sin(a);
            float3 p(0.128f * r * c, 0.008f + 0.140f * r * s, 0.392f + 0.096f * z);
            p.x *= 1.0f - 0.22f * MK_Smooth(-0.02f, -0.13f, p.y);              // zum Mund hin schmaler
            p.z += 0.020f * MK_Smooth(0.10f, -0.12f, p.y) * MK_Smooth(-0.2f, 0.8f, z);
            return p;
        };
        MK_Grid(md, nah ? 56 : 12, nah ? 80 : 12, kopf, [](float, float, float3 p)
            {
                const float y = p.y + 0.35f * p.x * p.x * 8.0f, wolke = 0.022f * (MK_Noise3(p * 34.0f) - 0.5f);
                // drei dunkle Querbinden: Scheitel, zwischen den Augen, unter den Fühlern
                float d = 0.95f * MK_Smooth(0.019f, 0.007f, std::fabs(y - 0.103f + wolke)) + 0.92f * MK_Smooth(0.017f, 0.006f, std::fabs(y - 0.052f + wolke)) * MK_Smooth(0.34f, 0.42f, p.z)
                    + 0.75f * MK_Smooth(0.013f, 0.004f, std::fabs(y + 0.008f + 1.4f * wolke)) * MK_Smooth(0.40f, 0.46f, p.z);
                d = m::max(d, 0.9f * MK_Smooth(0.345f, 0.325f, p.z));          // im Nacken dunkel
                d = m::max(d, 0.45f * MK_Smooth(0.007f, 0.002f, std::fabs(std::fabs(p.x) - 0.040f - 0.25f * (p.y + 0.12f))) * MK_Smooth(-0.015f, -0.04f, p.y)); // Stirnnähte
                return MK_Dunkel(d + 0.35f * MK_Sprenkel(p, 46.0f));
            });
        MK_Ellipsoid(md, float3(0, -0.076f, 0.462f), float3(0.054f, 0.026f, 0.032f), nah ? 12 : 5, nah ? 20 : 6, MK_Dunkel(0.05f));   // Kopfschild
        MK_Ellipsoid(md, float3(0, -0.108f, 0.455f), float3(0.042f, 0.034f, 0.024f), nah ? 12 : 5, nah ? 20 : 6, MK_Dunkel(0.28f));   // Oberlippe
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const float S = (float)sd;
            MK_Ellipsoid(md, float3(0.103f * S, 0.040f, 0.420f), float3(0.030f, 0.047f, 0.040f), nah ? 26 : 7, nah ? 30 : 8, MK_Mask(1, 1, 0, 0), float3(0.25f * S, -0.15f, 1.0f));
            if (!nah) continue;
            MK_Ellipsoid(md, float3(0.044f * S, 0.026f, 0.476f), float3(0.021f, 0.021f, 0.013f), 10, 16, MK_Dunkel(0.55f));      // Fühlergrube
            MK_Ellipsoid(md, float3(0.052f * S, -0.094f, 0.436f), float3(0.024f, 0.040f, 0.032f), 12, 16, MK_Dunkel(0.30f));     // Kiefer
            MK_Ellipsoid(md, float3(0.022f * S, -0.130f, 0.458f), float3(0.018f, 0.012f, 0.012f), 8, 10, MK_Dunkel(1.0f));       // Kieferspitze
            // Taster: Kiefertaster lang mit fünf, Lippentaster kurz mit drei Gliedern
            const float3 lang[6] = { float3(0.060f, -0.108f, 0.415f), float3(0.074f, -0.128f, 0.420f), float3(0.084f, -0.140f, 0.440f), float3(0.085f, -0.146f, 0.474f), float3(0.078f, -0.162f, 0.500f), float3(0.066f, -0.190f, 0.512f) };
            const float3 kurz[4] = { float3(0.026f, -0.140f, 0.425f), float3(0.034f, -0.160f, 0.440f), float3(0.038f, -0.170f, 0.468f), float3(0.034f, -0.185f, 0.494f) };
            for (int k = 0; k < 8; k++)
            {
                float3 p = k < 5 ? lang[k] : kurz[k - 5], q = k < 5 ? lang[k + 1] : kurz[k - 4];
                p.x *= S; q.x *= S;
                const float r = k < 5 ? 0.0066f : 0.0054f, ende = (k == 4 || k == 7) ? 1.35f : 1.12f;
                MK_Tube(md, 8, 10, [&](float t) { return m::lerp(p, q, t); }, [&](float t) { const float v = r * m::lerp(0.80f, ende, t) * MK_Cap(t, 0.16f); return float2(v, v); }, MK_Dunkel(k == 4 || k == 7 ? 0.02f : 0.16f));
            }
        }
        MK_Glied(md, nah ? 12 : 4, segs, [](float t) { return float3(0, -0.004f, 0.27f + 0.09f * t); }, [](float) { return float2(0.105f, 0.108f); }, [](float, float, float3) { return 0.7f; }); // Hals

        // Halsschild: Sattel, oben fast eben, seitlich steil hinunter, vorn und hinten ein schmaler Wulst
        auto schild = [](float t, float a)
        {
            const float c = std::cos(a), s = std::sin(a), rand = MK_Smooth(0.90f, 0.975f, t) + MK_Smooth(0.10f, 0.025f, t);
            const float w = (0.146f - 0.012f * t + 0.0035f * rand) * MK_Cap(t, 0.03f);
            float3 p(w * MK_SPow(c, 0.80f), 0.004f + 0.985f * w * MK_SPow(s, s > 0.0f ? 0.86f : 0.70f), 0.122f + 0.215f * t);
            p.y -= 0.004f * MK_Smooth(0.012f, 0.0f, std::fabs(p.x)) * (s > 0.0f ? 1.0f : 0.0f) * (1.0f - rand);           // Mittelfurche
            const float narbe = MK_Noise3(p * 60.0f) - 0.5f;
            return p + float3(c, s, 0) * (0.0022f * narbe);
        };
        MK_Grid(md, nah ? 60 : 10, nah ? 96 : 12, schild, [](float t, float a, float3 p)
            {
                const float s = std::sin(a), ax = std::fabs(p.x);
                // zwei große dunkle Felder neben der hellen Mitte, unten ein dunkler Streifen, sonst gesprenkelt
                const float dx = (ax - 0.062f) / 0.034f, dz = (p.z - 0.235f) / 0.066f;
                const float feld = MK_Smooth(1.30f, 0.65f, std::sqrt(dx * dx + dz * dz) + 0.55f * (MK_Noise3(p * 38.0f) - 0.5f)) * (s > 0.2f ? 1.0f : 0.0f);
                const float seite = MK_Smooth(0.030f, 0.012f, std::fabs(p.y - 0.022f)) * (std::fabs(s) < 0.6f ? 1.0f : 0.0f);
                const float rand = 0.6f * MK_Smooth(0.94f, 0.985f, t);
                const float bauch = s < -0.55f ? 0.0f : 1.0f;
                return MK_Dunkel(bauch * m::max(m::max(0.92f * feld, 0.85f * seite), m::max(rand, 0.62f * MK_Sprenkel(p, 40.0f))));
            });

        // Hinterleib: zehn Ringe, jeder schiebt sich hinten über den nächsten; Bauch flacher und hell, an der Seite eine Falte
        const float Ringe = 10.0f;
        MK_Grid(md, nah ? 220 : 22, segs, [Ringe](float t, float a)
            {
                const float u = 1.0f - t, f = m::frac(u * Ringe), c = std::cos(a), s = std::sin(a);
                float w = 0.140f * (1.0f + 0.05f * std::sin(2.2f * u)) * (1.0f - 0.66f * std::pow(m::max(0.0f, u), 3.0f)) * MK_Cap(t, 0.035f);
                w *= 0.985f + 0.034f * std::pow(f, 1.6f) - 0.030f * MK_Smooth(0.94f, 1.0f, f);
                w *= 1.0f - 0.045f * MK_Smooth(0.16f, 0.0f, std::fabs(s + 0.30f));
                return float3(w * c, 0.000f - 0.045f * u * u + (s > 0.0f ? 0.93f : 0.80f) * w * s, 0.150f - 0.645f * u);
            },
            [Ringe](float t, float a, float3 p)
            {
                const float u = 1.0f - t, f = m::frac(u * Ringe), s = std::sin(a), oben = MK_Smooth(-0.38f, -0.10f, s), wolke = MK_Noise3(p * 44.0f);
                float d = 0.90f * MK_Smooth(0.55f, 0.84f, f + 0.35f * (wolke - 0.5f)) * MK_Smooth(1.0f, 0.96f, f);     // dunkler Hinterrand, ganz am Saum hell
                const float fleck = std::fabs(std::fabs(p.x) - 0.055f) / 0.020f + std::fabs(f - 0.45f) / 0.32f;       // Fleckenreihe beidseits der Mitte
                d = m::max(d, 0.85f * MK_Smooth(1.15f, 0.55f, fleck + 0.5f * (wolke - 0.5f)) * (s > 0.0f ? 1.0f : 0.0f));
                d = m::max(d, 0.60f * MK_Sprenkel(p, 42.0f));
                d *= 1.0f - 0.85f * MK_Smooth(0.013f, 0.006f, std::fabs(p.x)) * (s > 0.0f ? 1.0f : 0.0f);              // helle Mittellinie
                return MK_Dunkel(d * oben + 0.20f * (1.0f - oben) * MK_Smooth(0.6f, 0.9f, f));
            });
        // Flügelanlagen der Larve: vier kleine Lappen, die flach auf dem Rücken liegen
        for (int k = 0; nah && k < 4; k++)
        {
            const float S = k & 1 ? 1.0f : -1.0f;
            const bool hinten = k >= 2;
            const float lang = hinten ? 0.150f : 0.105f, z0 = hinten ? 0.100f : 0.135f, breit = hinten ? 0.048f : 0.050f;
            MK_Grid(md, 26, 28, [=](float t, float a)
                {
                    const float u = 1.0f - t, b = breit * std::sqrt(m::max(0.0f, 1.0f - std::pow(u, 3.0f))) * MK_Cap(t, 0.06f), v = std::cos(a);
                    const float x = 0.068f + 0.10f * u * lang + b * v;
                    const float w = 0.1405f + (hinten ? 0.004f : 0.008f);
                    return float3(S * x, 0.93f * std::sqrt(m::max(0.0002f, w * w - x * x)) - 0.045f * u * 0.02f + 0.0028f * std::sin(a) + 0.0012f * std::cos(9.0f * v), z0 - lang * u);
                },
                [=](float t, float a, float3 p) { return MK_Dunkel(0.30f + 0.6f * MK_Smooth(0.35f, 0.0f, t) + 0.35f * MK_Smooth(0.3f, 0.8f, std::cos(16.0f * std::cos(a))) + 0.3f * (MK_Noise3(p * 60.0f) - 0.5f)); }, S < 0.0f);
        }
        // Hüften und Schenkelringe
        const float3 huefte[3] = { float3(0.080f, -0.088f, 0.262f), float3(0.088f, -0.092f, 0.150f), float3(0.092f, -0.066f, 0.030f) };
        for (int k = 0; nah && k < 6; k++)
        {
            const float S = k & 1 ? 1.0f : -1.0f;
            float3 h = huefte[k / 2]; h.x *= S;
            MK_Ellipsoid(md, h, float3(0.034f, 0.036f, 0.040f) * (k < 4 ? 0.95f : 1.25f), 12, 16, MK_Dunkel(0.30f));
        }
        // Schwanzborsten: lang, geringelt, dicht behaart
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const float S = (float)sd;
            auto weg = [S](float t) { return float3((0.040f + 0.150f * t + 0.05f * t * t) * S, -0.040f + 0.010f * t + 0.045f * t * t, -0.462f - 0.330f * t); };
            MK_Tube(md, nah ? 40 : 6, nah ? 12 : 5, weg, [](float t) { const float v = 0.0150f * (1.0f - 0.86f * t) * (1.0f + 0.05f * std::sin(120.0f * t)) * MK_Cap(t, 0.05f); return float2(v, v); }, MK_Dunkel(0.18f));
            for (int k = 0; nah && k < 110; k++)
            {
                const float t = 0.04f + 0.92f * MK_Hash01(501, (uint32_t)k), a = 2.0f * MK_Pi * MK_Hash01(502, (uint32_t)(k + 400 * sd));
                const float3 n(std::cos(a), std::sin(a), -0.45f);
                MK_Hair(md, weg(t), n, (k % 5 == 0 ? 0.095f : 0.045f) * (1.0f - 0.5f * t), k % 5 == 0 ? 0.0010f : 0.0008f, 0.3f, float3(0, 0, -1));
            }
        }
        if (!nah) return;
        // Kurzer Flaum überall, am Rand des Halsschilds steife Borsten
        for (int k = 0; k < 1500; k++)
        {
            const uint32_t i = (uint32_t)k;
            const float t = 0.05f + 0.90f * MK_Hash01(511, i), a = 2.0f * MK_Pi * MK_Hash01(512, i), lang = 0.012f + 0.014f * MK_Hash01(513, i);
            const float3 n(std::cos(a), std::sin(a), 0);
            float3 p;
            if (k < 420) p = schild(t, a);
            else if (k < 700) { p = kopf(t, a); if (p.z > 0.44f) continue; }
            else
            {
                const float u = 1.0f - t, w = 0.139f * (1.0f - 0.66f * std::pow(u, 3.0f));
                p = float3(w * n.x, -0.045f * u * u + (n.y > 0.0f ? 0.93f : 0.80f) * w * n.y, 0.150f - 0.645f * u);
            }
            MK_Hair(md, p, n * 0.55f + float3(0, 0, -1.0f), lang, 0.0009f);
        }
        for (int k = 0; k < 90; k++)
        {
            const float a = -0.7f + (MK_Pi + 1.4f) * (float)k / 89.0f, vorn = k & 1 ? 0.985f : 0.015f;
            const float3 p = schild(vorn, a), n(std::cos(a), std::sin(a), vorn > 0.5f ? 0.9f : -0.9f);
            MK_Hair(md, p, n, 0.028f + 0.016f * MK_Hash01(521, (uint32_t)k), 0.0013f, 0.3f, float3(0, 0, vorn > 0.5f ? 1.0f : -1.0f));
        }
    }

    /// Sprungbein-Schenkel, Länge 1 (Hüfte 0 bis Knie 1), +y = oben. Dicke Keule mit Fischgrät-Zeichnung, schlank zum Knie
    static void MK_CricketThighShape(MeshData& md, int detail)
    {
        const bool nah = detail == 0;
        static const std::vector<MK_Key> Profil = { { 0.0f, 0.050f, 0.052f, 0, 0 }, { 0.06f, 0.074f, 0.100f, 0, 0 }, { 0.16f, 0.088f, 0.146f, 0, 0 }, { 0.32f, 0.086f, 0.150f, 0, 0 }, { 0.52f, 0.066f, 0.110f, 0, 0 },
            { 0.72f, 0.043f, 0.066f, 0, 0 }, { 0.86f, 0.034f, 0.045f, 0, 0 }, { 0.94f, 0.040f, 0.052f, 0, 0 }, { 1.0f, 0.038f, 0.046f, 0, 0 } };
        auto form = [](float t, float a)
        {
            const float c = std::cos(a), s = std::sin(a), cap = MK_Cap(t, 0.03f), rx = MK_Profile(Profil, t, 0) * cap, ry = MK_Profile(Profil, t, 1) * cap;
            // außen zwei Längskiele, dazwischen flache schräge Rippen
            const float keule = MK_Smooth(0.04f, 0.14f, t) * MK_Smooth(0.86f, 0.70f, t), feld = MK_Smooth(0.75f, 0.45f, std::fabs(s)) * keule;
            const float rippe = std::cos(2.0f * MK_Pi * (t * 17.0f - 1.7f * std::fabs(s)));
            const float kiel = MK_Smooth(0.13f, 0.0f, std::fabs(std::fabs(s) - 0.70f)) * keule;
            const float rr = 1.0f + 0.030f * kiel + 0.020f * rippe * feld;
            return float3(rx * rr * MK_SPow(c, 0.88f), ry * rr * s + 0.020f * std::sin(MK_Pi * t), -0.012f + 1.02f * t);
        };
        MK_Grid(md, nah ? 130 : 14, nah ? 44 : 8, form, [](float t, float a, float3 p)
            {
                const float s = std::sin(a), feld = MK_Smooth(0.88f, 0.66f, std::fabs(s)) * MK_Smooth(0.05f, 0.14f, t) * MK_Smooth(0.86f, 0.72f, t);
                const float welle = 0.5f - 0.5f * std::cos(2.0f * MK_Pi * (t * 17.0f - 1.7f * std::fabs(s) + 0.35f * (MK_Noise3(p * 16.0f) - 0.5f)));
                float d = 0.85f * feld * MK_Smooth(0.35f, 0.80f, welle) * (0.6f + 0.6f * MK_Noise3(p * 11.0f));
                d = m::max(d, 0.80f * MK_Smooth(0.86f, 0.93f, t));                                  // Knie dunkel
                d = m::max(d, 0.55f * MK_Sprenkel(p, 17.0f) * MK_Smooth(-0.6f, 0.2f, s));
                d = m::max(d, 0.7f * MK_Smooth(0.10f, 0.03f, std::fabs(t - 0.70f) + 0.05f * MK_Noise3(p * 20.0f)) * MK_Smooth(-0.3f, 0.5f, s));
                return MK_Dunkel(d);
            });
        for (int k = 0; nah && k < 620; k++)
        {
            const uint32_t i = (uint32_t)k;
            const float t = 0.04f + 0.92f * MK_Hash01(531, i), a = 2.0f * MK_Pi * MK_Hash01(532, i);
            const float3 n(std::cos(a), std::sin(a), 0);
            MK_Hair(md, form(t, a), n * 0.6f + float3(0, 0, 1), 0.020f + 0.020f * MK_Hash01(533, i), 0.0012f);
        }
    }

    /// Schiene des Sprungbeins, Länge 1 ab Knie: schlank, hinten zwei Reihen beweglicher Dornen, am Ende Sporne. −y zeigt nach hinten außen
    static void MK_CricketShinShape(MeshData& md, int detail)
    {
        const bool nah = detail == 0;
        auto dick = [](float t) { return (0.034f - 0.008f * MK_Smooth(0.0f, 0.35f, t) + 0.006f * MK_Smooth(0.75f, 1.0f, t) + 0.010f * MK_Smooth(0.08f, 0.0f, t)) * MK_Cap(t, 0.03f); };
        MK_Glied(md, nah ? 60 : 8, nah ? 18 : 6, [](float t) { return float3(0, 0.018f * std::sin(MK_Pi * t), -0.01f + 1.02f * t); }, [&](float t) { const float v = dick(t); return float2(v, 1.12f * v); },
            [](float t, float, float3 p) { return m::max(0.55f * MK_Smooth(0.06f, 0.0f, t), 0.45f * MK_Sprenkel(p, 15.0f) + 0.5f * MK_Smooth(0.07f, 0.02f, std::fabs(t - 0.18f))); });
        if (!nah) return;
        auto dorn = [&](float3 p, float3 r, float lang)
        {
            r = m::normalize(r);
            MK_Tube(md, 8, 7, [&](float t) { return p + r * (lang * t) + float3(0, 0, 0.10f * lang * t * t); }, [&](float t) { const float v = 0.0085f * std::pow(1.0f - t, 0.75f) + 0.0004f; return float2(v, v); }, MK_Dunkel(0.10f));
            MK_Tube(md, 4, 6, [&](float t) { return p + r * (lang * (0.80f + 0.21f * t)) + float3(0, 0, 0.085f * lang); }, [&](float t) { const float v = 0.0034f * (1.0f - t) + 0.0003f; return float2(v, v); }, MK_Dunkel(1.0f));
        };
        for (int k = 0; k < 12; k++)
        {
            const float S = k & 1 ? 1.0f : -1.0f, t = 0.30f + 0.108f * (float)(k / 2) + 0.03f * (k & 1);
            dorn(float3(0.014f * S, 0.018f * std::sin(MK_Pi * t) + 0.018f, t), float3(0.75f * S, 0.55f, 0.85f), 0.085f + 0.020f * MK_Hash01(541, (uint32_t)k));
        }
        for (int k = 0; k < 6; k++)
        {
            const float S = k & 1 ? 1.0f : -1.0f, hoch = (float)(k / 2) - 1.0f;
            dorn(float3(0.022f * S, 0.020f * hoch, 0.985f), float3(0.50f * S, 0.30f * hoch, 1.0f), hoch == 0.0f ? 0.165f : 0.095f);
        }
        for (int k = 0; k < 420; k++)
        {
            const uint32_t i = (uint32_t)k;
            const float t = 0.03f + 0.95f * MK_Hash01(551, i), a = 2.0f * MK_Pi * MK_Hash01(552, i), v = dick(t);
            const float3 n(std::cos(a), std::sin(a), 0);
            MK_Hair(md, float3(v * n.x, 1.1f * v * n.y + 0.018f * std::sin(MK_Pi * t), t), n * 0.7f + float3(0, 0, 1), 0.020f + 0.018f * MK_Hash01(553, i), 0.0013f);
        }
    }

    /// Schenkel (schiene = false) oder Schiene der vorderen Beine, Länge 1
    static void MK_CricketLegShape(MeshData& md, int detail, bool schiene)
    {
        const bool nah = detail == 0;
        auto dick = [schiene](float t)
        {
            const float v = schiene ? 0.058f + 0.012f * MK_Smooth(0.10f, 0.0f, t) + 0.010f * MK_Smooth(0.8f, 1.0f, t) : 0.072f + 0.034f * std::sin(MK_Pi * std::pow(t, 0.75f)) - 0.012f * t;
            return v * MK_Cap(t, 0.06f);
        };
        MK_Glied(md, nah ? 44 : 6, nah ? 20 : 6, [](float t) { return float3(0, 0, -0.015f + 1.03f * t); }, [&](float t) { const float v = dick(t); return float2(0.84f * v, v); },
            [schiene](float t, float, float3 p)
            {
                const float w = 0.10f * (MK_Noise3(p * 13.0f) - 0.5f);
                const float binde = schiene ? MK_Smooth(0.12f, 0.05f, std::fabs(t - 0.24f + w)) + 0.8f * MK_Smooth(0.11f, 0.04f, std::fabs(t - 0.68f + w)) : MK_Smooth(0.13f, 0.05f, std::fabs(t - 0.50f + w)) + 0.9f * MK_Smooth(0.84f, 0.93f, t);
                return m::max(0.75f * binde, 0.60f * MK_Sprenkel(p, 15.0f));
            });
        for (int k = 0; nah && k < 260; k++)
        {
            const uint32_t i = (uint32_t)k + (schiene ? 900u : 0u);
            const float t = 0.04f + 0.92f * MK_Hash01(561, i), a = 2.0f * MK_Pi * MK_Hash01(562, i), v = dick(t);
            const float3 n(std::cos(a), std::sin(a), 0);
            const bool dorn = schiene && k < 14;
            MK_Hair(md, float3(0.84f * v * n.x, v * n.y, t), n * (dorn ? 1.1f : 0.8f) + float3(0, 0, 1), dorn ? 0.12f : 0.040f + 0.04f * MK_Hash01(563, i), dorn ? 0.0065f : 0.0021f);
        }
    }

    /// Fuß, Länge 1: langes erstes, sehr kurzes zweites, schlankes drittes Glied, zwei Krallen
    static void MK_CricketFootShape(MeshData& md, int detail)
    {
        const bool nah = detail == 0;
        const float ab[4] = { -0.02f, 0.52f, 0.64f, 0.92f };
        for (int k = 0; k < 3; k++)
        {
            const float z0 = ab[k], z1 = ab[k + 1], r = k == 0 ? 0.060f : k == 1 ? 0.052f : 0.042f;
            MK_Glied(md, nah ? 16 : 4, nah ? 14 : 5, [=](float t) { return float3(0, 0.02f * std::sin(MK_Pi * t), z0 + (z1 - z0 + 0.012f) * t); }, [=](float t) { const float v = r * (0.82f + 0.30f * t) * MK_Cap(t, 0.12f); return float2(v, v); },
                [](float t, float, float3 p) { return 0.15f + 0.55f * MK_Smooth(0.80f, 0.95f, t) + 0.3f * MK_Sprenkel(p, 14.0f); });
        }
        if (!nah) return;
        for (int sd = -1; sd <= 1; sd += 2)
        {
            const float S = (float)sd;
            MK_Tube(md, 10, 7, [S](float t) { return float3((0.018f + 0.075f * t) * S, 0.03f * std::sin(MK_Pi * t) - 0.055f * t * t, 0.905f + 0.13f * t); }, [](float t) { const float v = 0.017f * (1.0f - 0.9f * t); return float2(v, v); }, MK_Dunkel(0.75f));
            MK_Hair(md, float3(0.045f * S, 0.0f, 0.50f), float3(0.35f * S, -0.1f, 1.0f), 0.15f, 0.010f);
        }
        for (int k = 0; k < 170; k++)
        {
            const uint32_t i = (uint32_t)k;
            const float t = 0.03f + 0.86f * MK_Hash01(571, i), a = 2.0f * MK_Pi * MK_Hash01(572, i);
            const float3 n(std::cos(a), std::sin(a), 0);
            MK_Hair(md, n * 0.045f + float3(0, 0, t), n * 0.9f + float3(0, 0, 1), 0.050f + 0.035f * MK_Hash01(573, i), 0.0032f);
        }
    }

    /// Fühler, Länge 1: dickes Grundglied, dann eine lange, fadendünne Geißel aus vielen Gliedern, in weitem Bogen
    static void MK_CricketFeelerShape(MeshData& md, int detail)
    {
        const bool nah = detail == 0;
        auto weg = [](float t) { return float3(0.10f * t * t * t, 0.16f * std::sin(0.9f * MK_Pi * t) * (1.0f - 0.55f * t), t * (1.0f - 0.05f * t)); };
        MK_Tube(md, 10, nah ? 12 : 5, [&](float t) { return weg(0.030f * t); }, [](float t) { const float v = 0.0100f * MK_Cap(t, 0.22f); return float2(v, v); }, MK_Dunkel(0.25f));
        MK_Tube(md, 8, nah ? 12 : 5, [&](float t) { return weg(0.028f + 0.013f * t); }, [](float t) { const float v = 0.0068f * MK_Cap(t, 0.25f); return float2(v, v); }, MK_Dunkel(0.45f));
        MK_Tube(md, nah ? 240 : 16, nah ? 7 : 4, [&](float t) { return weg(0.038f + 0.962f * t); },
            [](float t) { const float v = 0.0050f * (1.0f - 0.78f * std::sqrt(t)) * (1.0f + 0.10f * std::sin(520.0f * t)); return float2(v, v); }, MK_Dunkel(0.55f));
    }
