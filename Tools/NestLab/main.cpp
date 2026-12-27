// nestlab rechnen SPIELSTAND Ameisen Stunden [Startwert]   Kolonie rechnen und speichern
// nestlab mitlaufen SPIELSTAND [Proben]                    Mitlauf-Kamera und freien Flug prüfen (AntRideCam.h)
// nestlab pflege SPIELSTAND [Proben]                       Wie viel der Königin zeigt ant.kamera pflege (mit Leibern und Brut im Weg)?
// nestlab steine SPIELSTAND                               Mitlauf-Kamera in Steinen oder außerhalb des Beckens?
// nestlab zeigen SPIELSTAND ORDNER [Seite] [Steilheit] [Ameise] [Bilder] [Abstand]   Erde (ganz und geöffnet), Tiere und Kammern für nest.py ausgeben
#include "AntMeshKit.h"
#include "Bruch.h"
#include "Erdwand.h"
#include "AntPose.h"
#include "AntRideCam.h"
#include "antsim/NestWindow.h"
#include "antsim/SaveGame.h"
#include "antsim/SimWorld.h"
#include "antsim/SurfaceNetsJob.h"
#include "antsim/AntRig.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace AntSim;

template <class T> static void Dump(const std::string& path, const std::vector<T>& v)
{
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f) { std::perror(path.c_str()); std::exit(1); }
	std::fwrite(v.data(), sizeof(T), v.size(), f);
	std::fclose(f);
}

static int Rechnen(int c, char** v)
{
	SoilSettings soil; AntSettings ants; MotionSettings mot;
	const int n = std::atoi(v[3]);
	if (n == 0) { ants.antCount = 400; ants.year.startStage = 2; ants.year.startSkipDays = 45.0f; } // 0 = gewachsene Kolonie nach dem 2. Winter mit voller Brut
	else { ants.startWorkers = n; ants.antCount = n; ants.colonyGrows = false; }
	SimWorld w; w.Init(&soil, &ants, c > 5 ? std::atoi(v[5]) : 1, &mot);
	const long long ticks = (long long)(std::atof(v[4]) * 72000.0);
	for (long long k = 0; k < ticks; k += 100)      // kleine Schritte, sonst entsteht nur ein Schacht
	{
		w.Step((int)std::min<long long>(100, ticks - k));
		if (k % 18000 == 0) { std::printf("%.2f h, Kammern %d\n", k / 72000.0, (int)w.Ants.Stats[AntStat::Chambers]); std::fflush(stdout); }
		if (k % 18000 == 0 && k) { SaveSnapshot s; s.Capture(w); auto b = s.Pack(); std::ofstream(v[2], std::ios::binary).write((const char*)b.data(), (std::streamsize)b.size()); }
	}
	SaveSnapshot s; s.Capture(w);
	auto b = s.Pack();
	std::ofstream(v[2], std::ios::binary).write((const char*)b.data(), (std::streamsize)b.size());
	return 0;
}

static int Pflege(int c, char** v)
{
	std::ifstream in(v[2], std::ios::binary);
	std::vector<char> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	SoilSettings soil; AntSettings ants; MotionSettings mot; SimWorld w;
	if (int e = SaveGame::Load((const byte*)b.data(), b.size(), w, &soil, &ants, &mot)) { std::printf("Laden: Fehler %d\n", e); return 1; }
	const GridInfo g = w.Soil.Grid; const float dt = 1.0f / 30.0f;
	auto fest = [&](const float3& p) { const int3 q = g.WorldToCell(p); return g.InBounds(q) && w.Soil.Cells[g.Index(q)] != CellType::Air; };
	AntRigSystem rig; rig.Ensure(w.Ants.Ants.Length()); AntVis::PoseFrame f; AntVis::PoseSettings ps; CutInfo cut;
	const float weit[3] = { 0.6f, 0.9f, 1.5f }; double alt[3] = {}, neu[3] = {}; int gut[3][2] = {}, n = 0;
	const int proben = c > 3 ? std::atoi(v[3]) : 20;
	for (int k = 0; k < proben; k++, n++)
	{
		for (int s = 0; s < 60; s++) { w.Step(10); w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil); }
		const float3 mitte = w.Motion.Bodies[0].thorax;
		AntVis::SelectDetail(w, rig, mitte, 1000.0f, 100000); rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
		f.Tick(dt); AntVis::BuildFrame(f, w, rig, cut, mitte, ps); AntVis::ShareBrood(f, w);
		for (int q = 0; q < 3; q++)
			for (int mit = 0; mit < 2; mit++)
			{
				AntCam::WatchCam cam;
				const AntCam::Pose p = cam.Step(mitte, weit[q], dt, w.Motion.Bodies, w.Motion.Bodies.Length(), 0, fest, mit ? &w.Motion.BroodShape : nullptr);
				const float s = AntCam::WatchCam::Seen(p.pos, w.Motion.Bodies, w.Motion.Bodies.Length(), 0, &w.Motion.BroodShape);
				(mit ? neu : alt)[q] += s; gut[q][mit] += s >= 0.6f;
			}
	}
	for (int q = 0; q < 3; q++) std::printf("Abstand %.1f cm: Königin frei zu sehen ohne Brut-Kenntnis %.2f (gut in %d von %d), mit %.2f (gut in %d von %d)\n", weit[q], alt[q] / n, gut[q][0], n, neu[q] / n, gut[q][1], n);
	return 0;
}

static void Erde(SimWorld& w, const NativeArray<byte>& cells, const CutInfo& cut, const std::string& name)
{
	const GridInfo g = w.Soil.Grid;
	std::vector<float3> P, N; std::vector<float2> S; std::vector<int> T;
	NativeArray<float3> V, Nn; NativeArray<float2> UV, WET; NativeArray<int> I, C, VM; NativeArray<float> Dn;
	const int mv = SurfaceNetsJob::MaxVertices();
	V.Allocate(mv); Nn.Allocate(mv); UV.Allocate(mv); WET.Allocate(mv); VM.Allocate(mv);
	I.Allocate(SurfaceNetsJob::MaxIndices()); C.Allocate(1 + 2 * SurfaceNetsJob::Submeshes); Dn.Allocate(SurfaceNetsJob::MaxDensity());
	for (int k = 0; k < g.chunks.x * g.chunks.y * g.chunks.z; k++)
	{
		SurfaceNetsJob job;
		job.grid = g; job.cut = cut; job.chunk = int3(k % g.chunks.x, (k / g.chunks.x) % g.chunks.y, k / (g.chunks.x * g.chunks.y)); job.textureTile = 1.5f;
		job.cells = cells; job.moisture = w.Soil.Moisture; job.fill = w.Soil.Fill; job.startSurface = w.Soil.StartSurface;
		job.vertices = V; job.normals = Nn; job.uvs = UV; job.wetness = WET; job.indices = I; job.vertexMap = VM; job.density = Dn; job.counts = C;
		job.Execute();
		int ic = 0;
		for (int s = 0; s < SurfaceNetsJob::Submeshes; s++) ic = std::max(ic, C[1 + s] + C[7 + s]);
		const int base = (int)P.size();
		for (int i = 0; i < C[0]; i++) { if (cut.open) WET[i].x = std::max(WET[i].x, 0.72f * RoomWall(g, cells, w.Soil.InitialHeight, V[i], Nn[i])); P.push_back(V[i]); N.push_back(Nn[i]); S.push_back(WET[i]); }
		for (int i = 0; i < ic; i++) T.push_back(base + I[i]);
	}
	Dump(name + "_p.bin", P); Dump(name + "_n.bin", N); Dump(name + "_w.bin", S); Dump(name + "_i.bin", T);
}

/// Mitlaufen und freier Flug nachrechnen: Ruhe des Bildes, Abstand zur Erde. Ameise 0 = Königin, -1 = zufällige.
/// Wie oft säße die Mitlauf-Kamera in einem Stein, Stamm oder unter der Landschaft? Alle Tiere, einige Augenblicke.
static int Steine(int c, char** v)
{
	std::ifstream in(v[2], std::ios::binary);
	std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
	SoilSettings soil; AntSettings ants; MotionSettings mot; SimWorld w;
	if (int e = SaveGame::Load((const byte*)b.data(), b.size(), w, &soil, &ants, &mot)) { std::printf("Laden: Fehler %d\n", e); return 1; }
	const GridInfo g = w.Soil.Grid;
	auto erde = [&](const float3& p) { const int3 q = g.WorldToCell(p); return g.InBounds(q) && w.Soil.Cells[g.Index(q)] != CellType::Air; };
	auto stein = [&](const float3& p) { float best = 9; for (const DecoBody& d : w.Habitat.DecoBodies) { float a; float3 n; if (d.Distance((p - g.origin) / g.cell, a, n)) best = std::min(best, a); } return best; };
	std::printf("Steine %d\n", (int)w.Habitat.DecoBodies.size());
	int alle = 0, imStein = 0, kopfImStein = 0, inErde = 0, draussen = 0, gewaehlt = 0;
	for (int k = 0; k < 1200; k++)
	{
		if (k % 3 == 0) w.Step(1);
		w.Motion.ScheduleBodies(1.0f / 60.0f, &w.Ants, &w.Soil);
		if (k < 120 || k % 120) continue;
		for (int i = 0; i < w.Ants.Ants.Length(); i++)
		{
			const AntBody& B = w.Motion.Bodies[i];
			if (!B.init || w.Ants.Ants[i].state == AntState::Unborn) continue;
			AntCam::RideCam r; const AntCam::Pose p = r.Step(B, 0, 0, 0, 0, erde);
			const int3 q = g.WorldToCell(p.pos);
			const bool rein = stein(p.pos) < 0.05f, raus = !g.InBounds(q);
			alle++; imStein += rein; kopfImStein += stein(B.head) < 0; inErde += erde(p.pos); draussen += raus;
			AntCam::RideCam r2; const AntCam::Pose p2 = r2.Step(B, 0, 0, 0, 0, [&](const float3& x) { return erde(x) || stein(x) < 0.15f; });
			gewaehlt += stein(p2.pos) < 0.05f;
			if (rein || raus) std::printf("  %4d Kopf %.2f %.2f %.2f hoch %.2f Stein %.2f Kopf %.2f Boden %.2f %s\n", i, B.head.x, B.head.y, B.head.z, B.up.y, stein(p.pos), stein(B.head), q.x >= 0 && q.z >= 0 && q.x < g.size.x && q.z < g.size.z ? g.origin.y + g.cell * w.Soil.HeightMap[q.x + g.size.x * q.z] : -1.f, raus ? "außerhalb" : "");
		}
	}
	std::printf("Blicke %d, Kamera im Stein %d (mit Rücksicht auf Steine %d), Kopf im Stein %d, in Erde %d, außerhalb %d\n", alle, imStein, gewaehlt, kopfImStein, inErde, draussen);
	return 0;
}

static int Mitlaufen(int c, char** v)
{
	std::ifstream in(v[2], std::ios::binary);
	std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
	SoilSettings soil; AntSettings ants; MotionSettings mot; SimWorld w;
	if (int e = SaveGame::Load((const byte*)b.data(), b.size(), w, &soil, &ants, &mot)) { std::printf("Laden: Fehler %d\n", e); return 1; }
	const GridInfo g = w.Soil.Grid;
	auto fest = [&](const float3& p) { const int3 q = g.WorldToCell(p); return g.InBounds(q) && w.Soil.Cells[g.Index(q)] != CellType::Air; };
	// tief in der Erde: auch ringsum überwiegend Erde (an der Kante liegt die gezeichnete Fläche noch vor der Kamera)
	auto tief = [&](const float3& p) { int n = 0; const float r = 0.04f; for (const float3& d : { float3(r, 0, 0), float3(-r, 0, 0), float3(0, r, 0), float3(0, -r, 0), float3(0, 0, r), float3(0, 0, -r) }) n += fest(p + d); return fest(p) && n >= 5; };
	const float dt = 1.0f / 60.0f;
	for (int k = 0; k < 120; k++) { if (k % 3 == 0) w.Step(1); w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil); }
	unsigned z = 7;
	auto rnd = [&] { z = z * 1664525u + 1013904223u; return (float)(z >> 8) / 16777216.0f; };
	const int proben = c > 3 ? std::atoi(v[3]) : 12;
	for (int n = 0; n < proben; n++)
	{
		const int i = n == 0 ? 0 : AntCam::PickRider(w.Motion.Bodies, w.Ants.Ants.Length(), -1, [&](int a) { const byte s = w.Ants.Ants[a].state; return s != AntState::Unborn && s != AntState::Queen; }, rnd);
		if (i < 0) break;
		AntCam::RideCam r; AntCam::Pose alt; float3 altSchritt;
		int fuehler = 0, inErde = 0, eng = 0, spruenge = 0, bilder = 0, steil = 0, dicht = 0, himmel = 0, schief = 0; double ruck = 0, kopf = 0, dreh = 0, drehMax = 0, weg = 0; float3 altKopf, altKs;
		for (int k = 0; k < 1200; k++)
		{
			if (k % 3 == 0) w.Step(1);
			w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
			const AntBody& B = w.Motion.Bodies[i];
			const AntCam::Pose p = r.Step(B, dt, 0, 0, 0, fest);
			if (k > 1)
			{
				const float3 s = p.pos - alt.pos, ks = B.head - altKopf;
				ruck += math::lengthsq(s - altSchritt); kopf += math::lengthsq(ks - altKs); weg += math::length(ks);
				const double d = std::acos(std::clamp((double)math::dot(p.fwd, alt.fwd), -1.0, 1.0)) * 57.3;
				dreh += d; drehMax = std::max(drehMax, d); if (math::length(s) > 0.15f) spruenge++;
				altSchritt = s; altKs = ks;
			}
			else if (k == 1) { altSchritt = p.pos - alt.pos; altKs = B.head - altKopf; }
			{
				// Beide Fühler (Mitte, geschätzt aus dem Kopf) im Bild? 84 Grad waagrecht, 16:9
				const float S = B.scale > 0.f ? B.scale : 1.f;
				const float3 vor = math::normalizesafe(B.head - B.thorax, float3(0, 0, 1)), quer = math::normalizesafe(math::cross(B.up, vor), float3(1, 0, 0)), rechts = math::normalizesafe(math::cross(p.up, p.fwd), float3(1, 0, 0)), hoch = math::cross(p.fwd, rechts);
				bool da = true;
				for (float q : { -0.06f, 0.06f })
				{
					const float3 zu = B.head + vor * (0.13f * S) + quer * (q * S) - p.pos;
					const float t = math::dot(zu, p.fwd);
					da &= t > 0.02f && std::fabs(math::dot(zu, rechts)) < 0.90f * t && std::fabs(math::dot(zu, hoch)) < 0.506f * t;
				}
				fuehler += da;
			}
			steil += std::fabs(p.fwd.y) > 0.8f; if (r.sky > 0.9f) { himmel += p.fwd.y > 0.35f; schief += p.up.y < 0.75f * std::sqrt(1.0f - p.fwd.y * p.fwd.y); } dicht += fest(p.pos + p.fwd * 0.2f); inErde += tief(p.pos); eng += r.reach < 0.99f; bilder++;
			alt = p; altKopf = B.head;
		}
		std::printf("Ameise %4d: Weg %5.1f cm, Ruck Kamera %.4f gegen Kopf %.4f mm, Drehung im Mittel %.2f, höchstens %.1f Grad je Bild, Sprünge %d, tief in Erde %d, Decke niedrig %d, Fühler im Bild %d, Blick steil %d, Himmel %d, schief %d, Erde dicht davor %d von %d Bildern\n",
			i, weg, 10 * std::sqrt(ruck / bilder), 10 * std::sqrt(kopf / bilder), dreh / bilder, drehMax, spruenge, inErde, eng, fuehler, steil, himmel, schief, dicht, bilder);
	}
	// Zuschauen bei Königin und Brut: nie in der Erde, freie Sicht aufs Ziel, ruhiges Bild
	for (int was = 1; was <= 2; was++)
	{
		AntCam::WatchCam cam; AntCam::Pose alt;
		int ziel = -1, drinnen = 0, verdeckt = 0, bilder = 0, pflege = 0; double abstand = 0, tempo = 0;
		for (int k = 0; k < w.Ants.BroodItems.Length() && ziel < 0; k++) if (w.Ants.BroodItems[k].stage != Brood::None && w.Ants.BroodItems[k].carrier == 0) ziel = k;
		if (was == 2 && ziel < 0) break;
		for (int k = 0; k < 1800; k++)
		{
			if (k % 3 == 0) w.Step(1);
			w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
			const int3 bc = was == 2 ? w.Ants.BroodItems[ziel].cell : int3(0, 0, 0);
			const float3 auf = was == 1 ? w.Motion.Bodies[0].thorax : g.origin + float3(bc.x + 0.5f, bc.y + 0.5f, bc.z + 0.5f) * g.cell;
			const AntCam::Pose p = cam.Step(auf, 0.9f, dt, w.Motion.Bodies, w.Ants.Ants.Length(), was == 1 ? 0 : -1, fest);
			const float l = math::length(auf - p.pos);
			bool zu = false; for (float d = 0.05f; d < l - 0.12f && !zu; d += 0.02f) zu = fest(p.pos + p.fwd * d);
			drinnen += fest(p.pos); verdeckt += zu; abstand += l; if (k > 0) tempo += math::length(p.pos - alt.pos) / dt;
			int an = 0; for (int i = 1; i < w.Motion.Food.Food.Length(); i++) { const auto& f = w.Motion.Food.Food[i]; an += was == 1 ? f.role == FoodRole::LickQueen : (f.role == FoodRole::LickBrood || f.role == FoodRole::FeedLarva); }
			pflege += an > 0; alt = p; bilder++;
		}
		std::printf("Zuschauen %s: in Erde %d, verdeckt %d von %d Bildern, Abstand %.2f cm, Kameratempo %.2f cm/s, irgendwo wird gepflegt in %d Bildern\n", was == 1 ? "Königin" : "Brut", drinnen, verdeckt, bilder, abstand / bilder, tempo / bilder, pflege);
	}
	// Freier Flug: aus der ersten Kammer mit zufälligen Richtungen los, die Kamera darf nie in die Erde geraten
	int drin = 0, schritte = 0; float weit = 0;
	for (int k = 0; k < w.Ants.Chambers.Length(); k++)
	{
		const float4 ch = w.Ants.Chambers[k];
		if (ch.w <= 0) continue;
		float3 p = g.origin + float3(ch.x + 0.5f, ch.y + 0.5f, ch.z + 0.5f) * g.cell;
		if (fest(p)) continue;
		const float3 start = p; float3 d(0, 0, 0); bool frei = false;
		for (int j = 0; j < 3000; j++)
		{
			if (j % 60 == 0) d = math::normalizesafe(float3(rnd() - 0.5f, rnd() - 0.5f, rnd() - 0.5f), float3(1, 0, 0));
			p = AntCam::Fly(p, d * (3.0f * dt), fest);
			if (!fest(p)) frei = true;
			drin += frei && fest(p); schritte++; weit = std::max(weit, math::length(p - start));
		}
	}
	std::printf("Freier Flug: %d Schritte, davon in der Erde %d, weiteste Strecke %.1f cm\n", schritte, drin, weit);
	return 0;
}

static int Zeigen(int c, char** v)
{
	const std::string dir = v[3];
	std::ifstream in(v[2], std::ios::binary);
	std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
	SoilSettings soil; AntSettings ants; MotionSettings mot; SimWorld w;
	if (int e = SaveGame::Load((const byte*)b.data(), b.size(), w, &soil, &ants, &mot)) { std::printf("Laden: Fehler %d\n", e); return 1; }
	const int side = c > 4 ? std::atoi(v[4]) : 0;
	AntRigSystem rig; rig.Ensure(w.Ants.Ants.Length());
	AntVis::PoseFrame f; AntVis::PoseSettings ps;
	ps.callowAge = ants.callowAge; ps.eggSeconds = ants.eggSeconds; ps.larvaSeconds = ants.larvaSeconds; ps.pupaSeconds = ants.pupaSeconds;
	const GridInfo g = w.Soil.Grid;
	const float3 mitte = g.origin + float3((float)g.size.x, (float)g.size.y, (float)g.size.z) * (g.cell * 0.5f);
	CutInfo cut; cut.topY = w.Soil.SoilTop;
	// Tiere wie im Spiel: Was mit der Erde weggelassen ist, fehlt (beim Mitlaufen ist nichts offen)
	NestWindow fenster;
	std::vector<float> relief;
	Deko::WandRelief(g, w.Soil.InitialHeight, side, relief);
	int3 heart(-99, -99, -99);
	for (int i = 0; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state == AntState::Queen) heart = w.Ants.Ants[i].cell; // Körper gibt es erst nach dem ersten Schritt
	std::vector<int3> brut;
	for (int i = 0; i < w.Ants.BroodItems.Length(); i++) if (w.Ants.BroodItems[i].stage != Brood::None) brut.push_back(w.Ants.BroodItems[i].cell);
	const std::vector<char> keep = NestKeep(w.Habitat, g);
	fenster.Build(g, w.Soil.Cells, w.Soil.InitialHeight, w.Ants.DistOut, side, c > 5 ? (float)std::atof(v[5]) : 1.3f, std::getenv("OFFEN") ? (float)std::atof(std::getenv("OFFEN")) : 1.0f, &relief, &heart, &keep, &brut);
	const float dt = 1.0f / 30.0f;
	// Mitlaufen: Kamera auf dieser Ameise (0 = Königin), damit nest.py dieselbe Sicht zeigt wie das Spiel
	const int reiter = c > 6 ? std::atoi(v[6]) : -1, bilder = c > 7 ? std::atoi(v[7]) : 240;
	CutInfo sichtbar = cut;
	if (reiter == -1) fenster.Apply(sichtbar);
	const float zurueck = c > 8 ? (float)std::atof(v[8]) : 0.0f;
	struct Treffer { float wert; int ameise, bild; };
	std::vector<AntCam::RideCam> alle; std::vector<Treffer> treffer;
	AntCam::RideCam ride; AntCam::WatchCam schau; AntCam::Pose sicht;
	auto fest = [&](const float3& p) { const int3 q = g.WorldToCell(p); return g.InBounds(q) && w.Soil.Cells[g.Index(q)] != CellType::Air; };
	for (int k = 0; k < bilder; k++)
	{
		if (k % 2 == 0) w.Step(1);
		w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
		if (reiter == -2)           // suchen: wer läuft gerade frei und hat andere vor sich?
		{
			const int n = w.Motion.Bodies.Length();
			alle.resize((size_t)n);
			for (int i = 0; i < n; i++)
			{
				const AntBody& B = w.Motion.Bodies[i];
				if (!B.init || w.Ants.Ants[i].state == AntState::Unborn) continue;
				const AntCam::Pose p = alle[(size_t)i].Step(B, dt, 0, 0, 0, fest);
				if (k < 60 || B.speed < 0.3f || alle[(size_t)i].reach < 0.95f || p.up.y < 0.6f || !fest(p.pos + float3(0, 0.9f, 0))) continue;
				float wert = 0;
				for (int j = 0; j < n && wert > -100; j++)
				{
					if (j == i || !w.Motion.Bodies[j].init) continue;
					const float3 d = w.Motion.Bodies[j].thorax - p.pos; const float l = math::length(d);
					if (l < 0.35f) wert = -1000;
					else if (l < 1.6f && math::dot(d, p.fwd) > 0.8f * l) { bool frei = true; for (float t = 0.05f; t < l - 0.08f && frei; t += 0.04f) frei = !fest(p.pos + d * (t / l)); wert += frei ? 1.0f : 0.0f; }
				}
				float weit = 0; while (weit < 2.0f && !fest(p.pos + p.fwd * weit)) weit += 0.05f;
				wert += weit;
				if (wert > 2.5f) treffer.push_back({ wert, i, k + 1 });
			}
			continue;
		}
		const bool ganz = reiter >= 0 && zurueck >= 0.35f && w.Ants.Ants[reiter].state == AntState::Queen && !std::getenv("VONHINTEN");
		if (ganz) { const AntBody& Q = w.Motion.Bodies[reiter]; sicht = schau.Step(math::lerp(Q.thorax, Q.gaster, 0.3f), zurueck + 0.45f, dt, w.Motion.Bodies, w.Motion.Bodies.Length(), reiter, fest, &w.Motion.BroodShape); }
		else if (reiter >= 0 && reiter < w.Motion.Bodies.Length()) sicht = ride.Step(w.Motion.Bodies[reiter], dt, 0, 0, zurueck, fest);
		AntVis::SelectDetail(w, rig, mitte, 1000.0f, 100000);
		rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
		f.Tick(dt);
		AntVis::BuildFrame(f, w, rig, sichtbar, mitte, ps);
		AntVis::ShareBrood(f, w);
		if (reiter >= 0) AntVis::ClearView(f, sicht.pos, reiter, zurueck, w.Motion.Bodies[reiter].head, w.Motion.Bodies[reiter].thorax, w.Motion.Bodies[reiter].gaster);
	}

	if (reiter >= 0) std::printf("Tier zu sehen: %.2f, Abstand %.2f cm\n", AntCam::WatchCam::Seen(sicht.pos, w.Motion.Bodies, w.Motion.Bodies.Length(), reiter), math::length(sicht.pos - w.Motion.Bodies[reiter].thorax));
	if (reiter == -2)
	{
		std::sort(treffer.begin(), treffer.end(), [](const Treffer& a, const Treffer& b) { return a.wert > b.wert; });
		for (size_t t = 0; t < treffer.size() && t < 25; t++) std::printf("Ameise %d Bild %d Wert %.1f\n", treffer[t].ameise, treffer[t].bild, treffer[t].wert);
		return 0;
	}

	// Ist die Königin zu sehen?
	for (int i = 0; i < w.Ants.Ants.Length(); i++)
		if (w.Ants.Ants[i].state == AntState::Queen)
		{
			const int3 q = w.Ants.Ants[i].cell; const float3 t = w.Motion.Bodies[i].thorax;
			const int u = side == 0 || side == 2 ? q.x : q.z, d = side == 0 ? q.z : side == 1 ? q.x : side == 2 ? g.size.z - 1 - q.z : g.size.x - 1 - q.x;
			if (std::getenv("TIEFER")) for (int k = 0; k < 8; k++) { const int3 c(q.x, q.y - k, q.z); std::printf("  y %d Zelle %d Öffnung %.1f weg %d\n", c.y, (int)w.Soil.Cells[g.Index(c)], fenster.Open[(size_t)u + (size_t)c.y * fenster.U] / (float)CutInfo::OpenUnit, (int)sichtbar.IsCut(c, g.size)); }
			std::printf("Königin u %d y %d Tiefe %d (anfangs %d %d %d), Öffnung dort %.1f, Körper %.2f %.2f %.2f, gezeichnet %d\n", u, q.y, d, heart.x, heart.y, heart.z,
				reiter == -1 ? fenster.Open[(size_t)u + (size_t)q.y * fenster.U] / (float)CutInfo::OpenUnit : 0.0f, t.x, t.y, t.z, (int)f.list[(int)AntVis::Part::QueenMesosoma].size());
		}

	// Tiere
	std::string js = "\"teile\":[";
	bool first = true;
	for (int p = 0; p < (int)AntVis::Part::Count; p++)
	{
		const auto& L = f.list[p];
		if (L.empty()) continue;
		AntVis::MeshData m = AntVis::BuildPart((AntVis::Part)p, 0);
		const std::string n = AntVis::PartName((AntVis::Part)p);
		Dump(dir + "/t_" + n + "_p.bin", m.pos); Dump(dir + "/t_" + n + "_n.bin", m.nrm); Dump(dir + "/t_" + n + "_c.bin", m.col); Dump(dir + "/t_" + n + "_i.bin", m.idx);
		std::vector<float> inst;
		for (const auto& i : L)
		{
			const float a[16] = { i.pos.x, i.pos.y, i.pos.z, i.fwd.x, i.fwd.y, i.fwd.z, i.up.x, i.up.y, i.up.z, i.scale.x, i.scale.y, i.scale.z, i.data.x, i.data.y, i.data.z, i.data.w };
			inst.insert(inst.end(), a, a + 16);
		}
		Dump(dir + "/t_" + n + "_x.bin", inst);
		js += std::string(first ? "" : ",") + "{\"name\":\"" + n + "\",\"gruppe\":" + std::to_string(AntVis::MaterialGroup((AntVis::Part)p)) + "}";
		first = false;
	}
	js += "]";

	Erde(w, w.Soil.Cells, cut, dir + "/ganz");

	const int X = g.size.x, Y = g.size.y, Z = g.size.z;
	const auto t0 = std::chrono::steady_clock::now();
	{
		// für Tools/Deko/boden_bild.js: Becken (Unreal: x = Sim z, y = Sim x) und Oberkante wie im Spiel
		float k[8];
		Deko::WandKante(g, w.Soil.InitialHeight, side, k);
		std::string s = "{\"seite\":" + std::to_string(side) + ",\"rand\":[" + std::to_string(g.origin.z) + "," + std::to_string(g.origin.z + g.size.z * g.cell) + "," + std::to_string(g.origin.x) + "," + std::to_string(g.origin.x + g.size.x * g.cell) + "],\"kante\":[";
		for (int i = 0; i < 8; i++) s += (i ? "," : "") + std::to_string(k[i]);
		std::ofstream(dir + "/wand.json") << s << "]}";
	}
	std::printf("Relief in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
	for (const auto& r : fenster.Rooms) std::printf("Kammer u %d..%d y %d..%d Tiefe %.0f\n", r.u0, r.u1, r.y0, r.y1, r.depth);
	std::printf("Öffnung in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
	Dump(dir + "/oeffnung.bin", fenster.Open);
	Deko::Bruch bruch;
	const auto t1 = std::chrono::steady_clock::now();
	Deko::BuildBruch(w, fenster, bruch);
	std::printf("Bruchfläche in %.1f ms: %d lose Teile, %d Wurzel-Dreiecke\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count(), (int)bruch.loose.size(), (int)bruch.roots.idx.size() / 3);
	std::vector<float> lose;
	for (const Deko::Inst& q : bruch.loose)
	{
		const float a[10] = { (float)q.mesh, q.pos.x, q.pos.y, q.pos.z, q.up.x, q.up.y, q.up.z, q.yaw, q.scale, q.tint };
		lose.insert(lose.end(), a, a + 10);
	}
	Dump(dir + "/lose.bin", lose);
	Dump(dir + "/wurzel_p.bin", bruch.roots.pos); Dump(dir + "/wurzel_n.bin", bruch.roots.nrm); Dump(dir + "/wurzel_u.bin", bruch.roots.uv); Dump(dir + "/wurzel_i.bin", bruch.roots.idx);
	fenster.Apply(cut);
	const int nest = fenster.NestColumns, tief = fenster.Lowest;
	const auto t2 = std::chrono::steady_clock::now();
	Erde(w, w.Soil.Cells, cut, dir + "/offen");
	std::printf("Erde mit Öffnung in %.0f ms (ein Kern, alle Chunks)\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t2).count());
	NativeArray<byte> cells; cells.Allocate(w.Soil.Cells.Length());
	for (int i = 0; i < cells.Length(); i++) cells[i] = w.Soil.Cells[i];
	// Schale: nur die Erde dicht um die Räume und eine Schicht unter der Oberfläche, der Rest weg
	std::vector<char> nahe(cells.Length(), 0);
	const int S = 5;
	for (int i = 0; i < cells.Length(); i++)
	{
		const int3 q = g.Coord(i);
		if (w.Soil.Cells[i] != CellType::Air || w.Ants.DistOut[i] >= 60000 || q.y >= w.Soil.InitialHeight[q.x + X * q.z] - 1) continue;
		for (int a1 = -S; a1 <= S; a1++) for (int b1 = -S; b1 <= S; b1++) for (int d = -S; d <= S; d++)
		{
			const int3 r = q + int3(a1, b1, d);
			if (g.InBounds(r) && a1 * a1 + b1 * b1 + d * d <= S * S - ((r.x * 7 + r.y * 13 + r.z * 5) % 9)) nahe[g.Index(r)] = 1;
		}
	}
	for (int i = 0; i < cells.Length(); i++)
	{
		const int3 q = g.Coord(i);
		if (!nahe[i] && q.y < w.Soil.InitialHeight[q.x + X * q.z] - 9 - (int)(3.0f * std::sin(q.x * 0.11f) * std::cos(q.z * 0.13f)) && cells[i] != CellType::Solid) cells[i] = CellType::Air;
	}
	Erde(w, cells, cut, dir + "/schale");

	FILE* j = std::fopen((dir + "/nest.json").c_str(), "w");
	std::fprintf(j, "{%s,\"cell\":%g,\"origin\":[%g,%g,%g],\"size\":[%g,%g,%g],\"oben\":%g,\"unten\":%g,\"side\":%d,\n\"kammern\":[", js.c_str(), g.cell, g.origin.x, g.origin.y, g.origin.z, X * g.cell, Y * g.cell, Z * g.cell,
		g.origin.y + w.Soil.SoilTop * g.cell, g.origin.y + tief * g.cell, side);
	first = true;
	for (int k = 0; k < w.Ants.Chambers.Length(); k++)
	{
		auto ch = w.Ants.Chambers[k]; auto sh = w.Ants.ChamberShape[k]; auto in2 = w.Ants.ChamberInfo[k];
		if (ch.w <= 0) continue;
		int tiere = 0;
		const float3 m = g.origin + float3(ch.x + 0.5f, ch.y + 0.5f, ch.z + 0.5f) * g.cell;
		for (int i = 0; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state != AntState::Unborn && math::distancesq(w.Motion.Bodies[i].thorax, m) < 1.0f) tiere++;
		std::fprintf(j, "%s\n{\"nr\":%d,\"m\":[%g,%g,%g],\"halb\":[%g,%g,%g],\"platz\":%g,\"gegraben\":%g,\"tiere\":%d}", first ? "" : ",", k, m.x, m.y, m.z, sh.x * g.cell, sh.y * g.cell, sh.z * g.cell, in2.x, in2.y, tiere);
		first = false;
	}
	const float3 kq = w.Motion.Bodies[0].thorax;
	std::fprintf(j, "],\n\"koenigin\":[%g,%g,%g]", kq.x, kq.y, kq.z);
	if (reiter >= 0) std::fprintf(j, ",\n\"sicht\":{\"pos\":[%g,%g,%g],\"fwd\":[%g,%g,%g],\"up\":[%g,%g,%g],\"fov\":%g,\"scharf\":%g}", sicht.pos.x, sicht.pos.y, sicht.pos.z,
		sicht.fwd.x, sicht.fwd.y, sicht.fwd.z, sicht.up.x, sicht.up.y, sicht.up.z, AntCam::RideFov, AntCam::RideFocusCm + zurueck);
	std::fprintf(j, "}\n");
	std::fclose(j);
	std::printf("%d Nestspalten, %d Instanzen, tiefste Zelle %d\n", nest, f.Total(), tief);
	return 0;
}

/// Kamera am Nest von allen vier Seiten: Welche Seite wird geöffnet, wie steil schaut sie, wie viel der Kammern ist frei?
static int Seiten(char** v)
{
	std::ifstream in(v[2], std::ios::binary);
	std::vector<char> b((std::istreambuf_iterator<char>(in)), {});
	SoilSettings soil; AntSettings ants; MotionSettings mot; SimWorld w;
	if (int e = SaveGame::Load((const byte*)b.data(), b.size(), w, &soil, &ants, &mot)) { std::printf("Laden: Fehler %d\n", e); return 1; }
	const GridInfo g = w.Soil.Grid;
	int3 heart(-99, -99, -99);
	for (int i = 0; i < w.Ants.Ants.Length(); i++) if (w.Ants.Ants[i].state == AntState::Queen) heart = w.Ants.Ants[i].cell;
	std::vector<int3> brut;
	for (int i = 0; i < w.Ants.BroodItems.Length(); i++) if (w.Ants.BroodItems[i].stage != Brood::None) brut.push_back(w.Ants.BroodItems[i].cell);
	const std::vector<char> keep = NestKeep(w.Habitat, g);
	for (int from = 0; from < 4; from++)
	{
		NestWindow own; own.Build(g, w.Soil.Cells, w.Soil.InitialHeight, w.Ants.DistOut, from, 1.3f, 1.0f, nullptr, &heart, &keep, &brut);
		const NestView a = own.Look(g, w.Soil.Cells, w.Soil.InitialHeight, from);
		NestView n; const int s = NestWindow::BestSide(g, w.Soil.Cells, w.Soil.InitialHeight, w.Ants.DistOut, from, &heart, &keep, &brut, n);
		const float3 m = (n.lo + n.hi) * 0.5f, k = n.hi - n.lo;
		std::printf("Blick von %d: eigene Seite frei %.0f %% bei %.0f/%.0f Grad; geöffnet %d, frei %.0f %% bei %.0f/%.0f Grad, Mitte %.1f %.1f %.1f, Kasten %.1f x %.1f x %.1f\n", from, 100 * a.seen, a.down, a.turn, s, 100 * n.seen, n.down, n.turn, m.x, m.y, m.z, k.x, k.y, k.z);
	}
	return 0;
}

int main(int c, char** v)
{
	const std::string a = c > 1 ? v[1] : "";
	if (a == "rechnen" && c > 4) return Rechnen(c, v);
	if (a == "zeigen" && c > 3) return Zeigen(c, v);
	if (a == "seiten" && c > 2) return Seiten(v);
	if (a == "pflege" && c > 2) return Pflege(c, v);
	if (a == "steine" && c > 2) return Steine(c, v);
	if (a == "mitlaufen" && c > 2) return Mitlaufen(c, v);
	std::printf("nestlab rechnen SPIELSTAND Ameisen Stunden [Startwert]\nnestlab zeigen SPIELSTAND ORDNER [Seite] [Steilheit] [Ameise] [Bilder] [Abstand]\nnestlab mitlaufen SPIELSTAND [Proben]\n");
	return 2;
}
