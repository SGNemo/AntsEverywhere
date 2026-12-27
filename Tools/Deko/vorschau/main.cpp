// dekoszene AUSGABE-ORDNER [Stunden] [Ameisen] [rund] [bach] [alt] [stand=DATEI.antsave]: rechnet das Terrarium, schreibt Sandoberfläche und Deko für bild.py
#include "BachForm.h"
#include "DekoLayout.h"
#include "Umland.h"
#include "Erdwand.h"
#include "antsim/SaveGame.h"
#include "antsim/SurfaceNetsJob.h"
#include <cstdio>
#include <cstdlib>
#include <string>

using AntSim::float2;
using AntSim::float3;
using AntSim::int3;

template <class T> static void Dump(const std::string& path, const std::vector<T>& v)
{
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f) { std::perror(path.c_str()); std::exit(1); }
	std::fwrite(v.data(), sizeof(T), v.size(), f);
	std::fclose(f);
}

int main(int argc, char** argv)
{
	const std::string dir = argc > 1 ? argv[1] : "out";
	const double hours = argc > 2 ? std::atof(argv[2]) : 0.0;
	AntSim::SoilSettings soil; AntSim::AntSettings ants; AntSim::MotionSettings mot;
	if (argc > 3) ants.startWorkers = std::atoi(argv[3]);
	for (int i = 4; i < argc; i++)
	{
		const std::string a = argv[i];
		if (a == "rund") soil.roundGlass = true;
		if (a == "bach") ants.habitat.streamOn = true;
		if (a == "alt") ants.habitat.biotope = false;
	}
	AntSim::SimWorld w;
	w.Init(&soil, &ants, 1, &mot);
	for (int i = 4; i < argc; i++)
		if (std::string(argv[i]).rfind("stand=", 0) == 0)              // Spielstand statt frischem Becken
		{
			FILE* fs = std::fopen(argv[i] + 6, "rb");
			if (!fs) { std::perror(argv[i]); return 1; }
			std::vector<AntSim::byte> d;
			for (int c; (c = std::fgetc(fs)) != EOF;) d.push_back((AntSim::byte)c);
			std::fclose(fs);
			const auto e = AntSim::SaveGame::Load(d.data(), d.size(), w, &soil, &ants, &mot);
			if (e != AntSim::SaveError::None) { std::printf("Spielstand: Fehler %d\n", (int)e); return 1; }
		}
	std::vector<Deko::Inst> inst;
	Deko::Build(w, inst);
	std::vector<AntSim::GroundGrain> grains;
	Deko::Grains(inst, grains);
	w.Motion.Sdf.grainMap.Set(grains, w.Soil);
	for (long long k = 0, n = (long long)(hours * 3600.0 * 20.0); k < n; k += 200) w.Step((int)std::min<long long>(200, n - k));

	const AntSim::GridInfo g = w.Soil.Grid;
	std::vector<float3> P, N; std::vector<float2> S; std::vector<int> T;
	AntSim::NativeArray<float3> V, Nn; AntSim::NativeArray<float2> UV, WET; AntSim::NativeArray<int> I, C, VM; AntSim::NativeArray<float> Dn;
	const int mv = AntSim::SurfaceNetsJob::MaxVertices();
	V.Allocate(mv); Nn.Allocate(mv); UV.Allocate(mv); WET.Allocate(mv); VM.Allocate(mv);
	I.Allocate(AntSim::SurfaceNetsJob::MaxIndices()); C.Allocate(1 + 2 * AntSim::SurfaceNetsJob::Submeshes); Dn.Allocate(AntSim::SurfaceNetsJob::MaxDensity());
	AntSim::CutInfo cut; cut.topY = w.Soil.SoilTop;
	for (int cz = 0; cz < g.chunks.z; cz++)
		for (int cy = 0; cy < g.chunks.y; cy++)
			for (int cx = 0; cx < g.chunks.x; cx++)
			{
				AntSim::SurfaceNetsJob job;
				job.grid = g; job.cut = cut; job.chunk = int3(cx, cy, cz); job.textureTile = 1.5f;
				job.cells = w.Soil.Cells; job.moisture = w.Soil.Moisture; job.fill = w.Soil.Fill; job.startSurface = w.Soil.StartSurface;
				job.vertices = V; job.normals = Nn; job.uvs = UV; job.wetness = WET; job.indices = I; job.vertexMap = VM; job.density = Dn; job.counts = C;
				job.Execute();
				int ic = 0;
				for (int s = 0; s < AntSim::SurfaceNetsJob::Submeshes; s++) ic = std::max(ic, C[1 + s] + C[7 + s]);
				const int base = (int)P.size();
				for (int k = 0; k < C[0]; k++) { Deko::RoughGlassEdge(g, V[k]); P.push_back(V[k]); N.push_back(Nn[k]); WET[k].x = std::max(WET[k].x, Deko::BankWet(w.Habitat, V[k])); S.push_back(WET[k]); }
				for (int k = 0; k < ic; k++) T.push_back(base + I[k]);
			}
	Dump(dir + "/sand_p.bin", P); Dump(dir + "/sand_n.bin", N); Dump(dir + "/sand_w.bin", S); Dump(dir + "/sand_i.bin", T);

	Deko::Bach bach;
	const bool mitBach = Deko::BuildBach(w, bach);
	if (mitBach) { Dump(dir + "/bach_p.bin", bach.pos); Dump(dir + "/bach_n.bin", bach.normal); Dump(dir + "/bach_t.bin", bach.tief); Dump(dir + "/bach_f.bin", bach.fluss); Dump(dir + "/bach_i.bin", bach.tri); }

	Deko::UmlandFeld um[Deko::UmlandFelder];                       // Landschaft ringsum
	Deko::BuildUmland(w, g.origin.y - 26.45f, um);
	FILE* fu = std::fopen((dir + "/umland.json").c_str(), "w");
	std::fprintf(fu, "[");
	for (int s = 0; s < Deko::UmlandFelder; s++)
	{
		const std::string k = dir + "/umland" + std::to_string(s);
		Dump(k + "_p.bin", um[s].pos); Dump(k + "_n.bin", um[s].normal); Dump(k + "_i.bin", um[s].tri);
		if (!um[s].bach.tri.empty()) { Dump(dir + "/ulauf_p.bin", um[s].bach.pos); Dump(dir + "/ulauf_t.bin", um[s].bach.tief); Dump(dir + "/ulauf_i.bin", um[s].bach.tri); }
		std::fprintf(fu, "%s[", s ? ",\n" : "");
		for (size_t i = 0; i < um[s].inst.size(); i++)
		{
			const Deko::Inst& q = um[s].inst[i];
			std::fprintf(fu, "%s[%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f]", i ? "," : "", q.mesh, q.pos.x, q.pos.y, q.pos.z, q.up.x, q.up.y, q.up.z, q.yaw, q.scale, q.tint);
		}
		std::fprintf(fu, "]");
		std::printf("Umland %d: %d Teile, %d Dreiecke\n", s, (int)um[s].inst.size(), (int)um[s].tri.size() / 3);
	}
	std::fprintf(fu, "]\n");
	std::fclose(fu);

	FILE* fw = std::fopen((dir + "/wand.json").c_str(), "w");
	std::fprintf(fw, "{");
	for (int s = 0; s < Deko::UmlandSeiten; s++)                   // Erdwand je Seite: beide Enden und das Stück vor dem Becken
	{
		Deko::WandNetz wand[2];
		unsigned long long stand = 0;
		Deko::BuildWandEnden(w, g.origin.y - 26.45f, s, wand[0]);
		Deko::BuildWandBecken(w, cut, g.origin.y - 26.45f, s, stand, wand[1]);
		for (int k = 0; k < 2; k++)
		{
			const std::string n = dir + "/wand" + std::to_string(s) + std::to_string(k);
			Dump(n + "_p.bin", wand[k].pos); Dump(n + "_u.bin", wand[k].uv); Dump(n + "_n.bin", wand[k].normal); Dump(n + "_h.bin", wand[k].hang); Dump(n + "_f.bin", wand[k].fein); Dump(n + "_i.bin", wand[k].tri);
			std::printf("Wand %d%d: %d Dreiecke, %d Teile\n", s, k, (int)wand[k].tri.size() / 3, (int)wand[k].inst.size());
			std::fprintf(fw, "%s\"%d%d\":[", s + k ? ",\n" : "", s, k);
			for (size_t i = 0; i < wand[k].inst.size(); i++)
			{
				const Deko::Inst& q = wand[k].inst[i];
				std::fprintf(fw, "%s[%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f]", i ? "," : "", q.mesh, q.pos.x, q.pos.y, q.pos.z, q.up.x, q.up.y, q.up.z, q.yaw, q.scale, q.tint);
			}
			std::fprintf(fw, "]");
		}
	}

	std::fprintf(fw, "}\n");
	std::fclose(fw);

	FILE* f = std::fopen((dir + "/szene.json").c_str(), "w");
	std::fprintf(f, "{\"erde\":%g,\"rund\":%g,\"size\":[%g,%g,%g],\"origin\":[%g,%g,%g],\n\"items\":{", soil.soilHeight * g.cell, g.roundR * g.cell, g.size.x * g.cell, g.size.y * g.cell, g.size.z * g.cell, g.origin.x, g.origin.y, g.origin.z);
	for (int k = 1; k <= 7; k++)
	{
		const AntSim::HabitatItem& it = w.Habitat.Item(k);
		std::fprintf(f, "%s\"%d\":[%g,%g,%g,%g,%g]", k > 1 ? "," : "", k, g.origin.x + (it.pos.x + 0.5f) * g.cell, g.origin.y + it.pos.y * g.cell, g.origin.z + (it.pos.z + 0.5f) * g.cell, it.half.x * g.cell, it.half.y * 2 * g.cell);
	}
	std::fprintf(f, "},\n\"bach\":[%g,%g,%g,%g,%g,%g],\n\"aphids\":[", bach.fels.x, bach.fels.y, bach.fels.z, bach.fall.x, bach.fall.y, bach.fall.z);
	for (int k = 0, c = 0; k < w.Habitat.Aphids.Length(); k++)
		if (w.Habitat.Aphids[k].alive) { const float3 p = g.Center(w.Habitat.Aphids[k].cell); std::fprintf(f, "%s[%g,%g,%g]", c++ ? "," : "", p.x, p.y, p.z); }
	std::fprintf(f, "],\n\"ants\":[");
	for (int k = 0, c = 0; k < w.Ants.Ants.Length(); k++)
		if (w.Ants.Ants[k].state != AntSim::AntState::Unborn) { const float3 p = g.Center(w.Ants.Ants[k].cell); std::fprintf(f, "%s[%g,%g,%g]", c++ ? "," : "", p.x, p.y, p.z); }
	std::fprintf(f, "],\n\"meshes\":[");
	for (int k = 0; k < Deko::MeshCount; k++) std::fprintf(f, "%s[\"%s\",\"%s\"]", k ? "," : "", Deko::MeshNames[k], Deko::MeshMaterials[k]);
	std::fprintf(f, "],\n\"inst\":[");
	int cnt[Deko::MeshCount] = {}, buried = 0;
	bool first = true;
	for (Deko::Inst q : inst)
	{
		float dy = 0;
		if (q.column >= 0)
		{
			dy = g.origin.y + (float)(w.Soil.HeightMap[q.column] + 1) * g.cell - q.ground;
			if (dy > 0 && Deko::Aushubkruemel(q.mesh, q.scale))
			{
				float h;
				q.scale *= Deko::Aushub(w, q.column, Deko::Fleckrand(q.mesh) * q.scale / g.cell, h, q.up);
				q.pos.y = g.origin.y + h * g.cell - 0.005f;
				dy = 0;
			}
			else if (q.height < 0.0f) continue; // Vorrat ohne Aushub
			if (dy > std::fmax(q.height, 0.0f)) { buried++; continue; }
			if (dy > 0) dy = 0;
		}
		cnt[q.mesh]++;
		std::fprintf(f, "%s[%d,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f,%.3f,%.4f,%.3f]", first ? "" : ",\n", q.mesh, q.pos.x, q.pos.y + dy, q.pos.z, q.up.x, q.up.y, q.up.z, q.yaw, q.scale, q.tint);
		first = false;
	}
	std::fprintf(f, "]}\n");
	std::fclose(f);
	for (int k = 0; k < Deko::MeshCount; k++) std::printf("%s %d; ", Deko::MeshNames[k], cnt[k]);
	std::printf("\nBach: %d Dreiecke; zusammen %d, verschüttet %d, Sand %d Dreiecke\n", (int)bach.tri.size() / 3, (int)inst.size(), buried, (int)T.size() / 3);
	return 0;
}
