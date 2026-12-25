// nestlab rechnen SPIELSTAND Ameisen Stunden [Startwert]   Kolonie rechnen und speichern
// nestlab zeigen SPIELSTAND ORDNER [Seite]                 Erde (ganz und geöffnet), Tiere und Kammern für nest.py ausgeben
#include "AntMeshKit.h"
#include "AntPose.h"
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
	ants.startWorkers = n; ants.antCount = n; ants.colonyGrows = false;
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
		for (int i = 0; i < C[0]; i++) { P.push_back(V[i]); N.push_back(Nn[i]); S.push_back(WET[i]); }
		for (int i = 0; i < ic; i++) T.push_back(base + I[i]);
	}
	Dump(name + "_p.bin", P); Dump(name + "_n.bin", N); Dump(name + "_w.bin", S); Dump(name + "_i.bin", T);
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
	const float dt = 1.0f / 30.0f;
	for (int k = 0; k < 240; k++)
	{
		if (k % 2 == 0) w.Step(1);
		w.Motion.ScheduleBodies(dt, &w.Ants, &w.Soil);
		AntVis::SelectDetail(w, rig, mitte, 1000.0f, 100000);
		rig.Schedule(&w.Motion, &w.Ants, &w.Soil);
		f.Tick(dt);
		AntVis::BuildFrame(f, w, rig, cut, mitte, ps);
		AntVis::ShareBrood(f, w);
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
	NestWindow fenster;
	const auto t0 = std::chrono::steady_clock::now();
	fenster.Build(g, w.Soil.Cells, w.Soil.InitialHeight, w.Ants.DistOut, side, c > 5 ? (float)std::atof(v[5]) : 1.6f);
	std::printf("Öffnung in %.1f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
	fenster.Apply(cut);
	const int nest = fenster.NestColumns, tief = fenster.Lowest;
	Erde(w, w.Soil.Cells, cut, dir + "/offen");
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
	std::fprintf(j, "],\n\"koenigin\":[%g,%g,%g]}\n", kq.x, kq.y, kq.z);
	std::fclose(j);
	std::printf("%d Nestspalten, %d Instanzen, tiefste Zelle %d\n", nest, f.Total(), tief);
	return 0;
}

int main(int c, char** v)
{
	const std::string a = c > 1 ? v[1] : "";
	if (a == "rechnen" && c > 4) return Rechnen(c, v);
	if (a == "zeigen" && c > 3) return Zeigen(c, v);
	std::printf("nestlab rechnen SPIELSTAND Ameisen Stunden [Startwert]\nnestlab zeigen SPIELSTAND ORDNER [Seite] [Steilheit]\n");
	return 2;
}
