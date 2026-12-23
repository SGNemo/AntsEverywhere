#include <algorithm>
// introlab AUSGABE wiese            : Formen und Pflanzen der Wiese
// introlab AUSGABE film T1 T2 ...   : Bilder des Hochzeitsflugs zu diesen Sekunden
// introlab AUSGABE glas TAG1 ...    : Reagenzglas nach so vielen Tagen (Nest-Nummer 1)
// introlab AUSGABE pruefen          : Kennzahlen (Füße am Boden, Lücken, Rechenzeit)
#include "Intro/Core/IntroFilm.h"
#include "Intro/Core/TubeScene.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
using namespace Intro;
namespace m = AntSim::math;

static void Mesh_(const std::string& path, const AntVis::MeshData& md)
{
	FILE* f = std::fopen(path.c_str(), "wb");
	if (!f) { std::perror(path.c_str()); std::exit(1); }
	const int n[2] = { md.Vertices(), (int)md.idx.size() };
	std::fwrite(n, 4, 2, f);
	std::fwrite(md.pos.data(), 12, md.pos.size(), f);
	std::fwrite(md.nrm.data(), 12, md.nrm.size(), f);
	std::fwrite(md.uv.data(), 8, md.uv.size(), f);
	std::fwrite(md.col.data(), 16, md.col.size(), f);
	std::fwrite(md.idx.data(), 4, md.idx.size(), f);
	std::fclose(f);
}

static void Ants(FILE* f, const AntVis::PoseFrame& p)
{
	std::fprintf(f, "\"ants\":[");
	bool first = true;
	for (int k = 0; k < (int)AntVis::Part::Count; k++)
		for (const AntVis::Inst& i : p.list[k])
		{
			std::fprintf(f, "%s[%d,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g,%g]", first ? "" : ",", k, i.pos.x, i.pos.y, i.pos.z, i.fwd.x, i.fwd.y, i.fwd.z, i.up.x, i.up.y, i.up.z,
				i.scale.x, i.scale.y, i.scale.z, i.data.x, i.data.y, i.data.z, i.data.w);
			first = false;
		}
	std::fprintf(f, "]");
}

int main(int argc, char** argv)
{
	if (argc < 3) { std::fprintf(stderr, "introlab AUSGABE wiese|film|glas|pruefen [...]\n"); return 2; }
	const std::string dir = argv[1], what = argv[2];
	if (what == "wiese")
	{
		AntVis::MeshData a, b;
		Film::GroundMesh(a, b); Mesh_(dir + "/boden_fein.bin", a); Mesh_(dir + "/boden_grob.bin", b);
		Film::StalkMesh(a); Mesh_(dir + "/halm.bin", a);
		Film::DomeMesh(a, 3000.0f); Mesh_(dir + "/himmel.bin", a);
		TubeGlassMesh(a); Mesh_(dir + "/glas.bin", a);
		TubeWaterMesh(a); Mesh_(dir + "/wasser.bin", a);
		TubeBubbleMesh(a); Mesh_(dir + "/blase.bin", a);
		TubeShadowMesh(a); Mesh_(dir + "/schatten.bin", a);
		TubeCottonMesh(a, 0); Mesh_(dir + "/watte0.bin", a);
		TubeCottonMesh(a, 1); Mesh_(dir + "/watte1.bin", a);
		for (int k = 0; k < (int)AntVis::Part::Count; k++) Mesh_(dir + "/teil_" + std::to_string(k) + ".bin", AntVis::BuildPart((AntVis::Part)k, 0));
		std::vector<Placed> s;
		Film::Scene(s);
		FILE* f = std::fopen((dir + "/wiese.json").c_str(), "w");
		const float3 sun = Film::SunDirection();
		const TubePose T = Film::Tube();
		std::fprintf(f, "{\"sun\":[%g,%g,%g],\"tube\":[%g,%g,%g,%g,%g,%g],\"groups\":[", sun.x, sun.y, sun.z, T.pos.x, T.pos.y, T.pos.z, T.axis.x, T.axis.y, T.axis.z);
		for (int k = 0; k < (int)AntVis::Part::Count; k++) std::fprintf(f, "%s%d", k ? "," : "", AntVis::MaterialGroup((AntVis::Part)k));
		std::fprintf(f, "],\"meshes\":[");
		for (int k = 0; k < MeshCount; k++) std::fprintf(f, "%s\"%s\"", k ? "," : "", MeshNames[k]);
		std::fprintf(f, "],\"inst\":[");
		for (size_t k = 0; k < s.size(); k++) std::fprintf(f, "%s[%d,%g,%g,%g,%g,%g,%g,%g,%g,%g]", k ? "," : "", s[k].mesh, s[k].pos.x, s[k].pos.y, s[k].pos.z, s[k].up.x, s[k].up.y, s[k].up.z, s[k].yaw, s[k].scale, s[k].tint);
		std::fprintf(f, "]}");
		std::fclose(f);
		std::printf("%zu Pflanzen und Steine\n", s.size());
		return 0;
	}
	if (what == "kino" && argc == 6)
	{
		// introlab AUSGABE kino VON BIS RATE : Gelenke aller Tiere und Kamera als Zeitreihe für den vorgerechneten Film (kino/film3d.py)
		Film film; Frame fr;
		std::vector<Walker> tiere;
		fr.animals = &tiere;
		const double t0 = std::atof(argv[3]), t1 = std::atof(argv[4]), rate = std::atof(argv[5]);
		FILE* f = std::fopen((dir + "/kino.json").c_str(), "w");
		if (!f) { std::perror("kino.json"); return 1; }
		auto v3 = [&](const float3& v) { std::fprintf(f, "%.5f,%.5f,%.5f", v.x, v.y, v.z); };
		std::fprintf(f, "[");
		for (int i = 0; t0 + i / rate <= t1 + 1e-6; i++)
		{
			const float t = (float)(t0 + i / rate);
			film.At(t, fr);
			const Camera& c = fr.cam;
			std::fprintf(f, "%s{\"t\":%.5f,\"cam\":[", i ? ",\n" : "", t); v3(c.pos); std::fprintf(f, ","); v3(c.target);
			std::fprintf(f, "],\"fov\":%g,\"focus\":%g,\"blur\":%g,\"fill\":%g,\"black\":%g,\"textAlpha\":%g,\"text\":\"%s\",\"ab\":[", c.fov, c.focus, c.blur, c.fill, fr.black, fr.textAlpha, fr.text);
			for (int k = 0; k < 2; k++) { std::fprintf(f, k ? "," : ""); v3(fr.dropped[k]); std::fprintf(f, ","); v3(fr.droppedUp[k]); }
			std::fprintf(f, "],\"tiere\":{");
			for (size_t k = 0; k < tiere.size(); k++)
			{
				// id: art, Größe, luft, offen, Schlag, Schlagphase, Flügel links/rechts, dann Kopf, Brust, Leib, auf, vor, Kopf vor, Kopf auf, 24 Gelenke
				const Walker& w = tiere[k];
				Skeleton o;
				w.Bones(t, o);
				std::fprintf(f, "%s\"%u\":[%d,%.4f,%d,%.4f,%.4f,%.4f,%d,%d", k ? "," : "", w.id, (int)w.sex, w.size, w.air ? 1 : 0, w.open, w.beat, w.FlapPhase(t), w.wing[0] ? 1 : 0, w.wing[1] ? 1 : 0);
				for (const float3& v : { o.head, o.thorax, o.gaster, o.up, o.fwd, o.headFwd, o.headUp }) { std::fprintf(f, ","); v3(v); }
				for (const float3& v : o.joint) { std::fprintf(f, ","); v3(v); }
				std::fprintf(f, "]");
			}
			std::fprintf(f, "}}");
		}
		std::fprintf(f, "]\n");
		std::fclose(f);
		return 0;
	}
	if (what == "hoehe" && argc == 8)
	{
		// introlab AUSGABE hoehe X0 Z0 X1 Z1 SCHRITT : Bodenhöhen als float32-Gitter (Zeilen = z)
		const double x0 = std::atof(argv[3]), z0 = std::atof(argv[4]), x1 = std::atof(argv[5]), z1 = std::atof(argv[6]), d = std::atof(argv[7]);
		FILE* f = std::fopen((dir + "/hoehe.bin").c_str(), "wb");
		if (!f) { std::perror("hoehe.bin"); return 1; }
		for (int k = 0; z0 + k * d <= z1 + 1e-6; k++)
			for (int i = 0; x0 + i * d <= x1 + 1e-6; i++) { const float h = Film::Ground((float)(x0 + i * d), (float)(z0 + k * d)); std::fwrite(&h, 4, 1, f); }
		std::fclose(f);
		return 0;
	}
	if (what == "film")
	{
		Film film; Frame fr;
		for (int k = 3; k < argc; k++)
		{
			const float t = (float)std::atof(argv[k]);
			film.At(t, fr);
			FILE* f = std::fopen((dir + "/bild_" + argv[k] + ".json").c_str(), "w");
			const Camera& c = fr.cam;
			std::fprintf(f, "{\"cam\":[%g,%g,%g,%g,%g,%g],\"fov\":%g,\"focus\":%g,\"blur\":%g,\"fill\":%g,\"black\":%g,\"textAlpha\":%g,\"text\":\"%s\",", c.pos.x, c.pos.y, c.pos.z, c.target.x, c.target.y, c.target.z, c.fov, c.focus, c.blur, c.fill, fr.black, fr.textAlpha, fr.text);
			Ants(f, fr.ants);
			std::fprintf(f, "}");
			std::fclose(f);
		}
		return 0;
	}
	if (what == "glas")
	{
		for (int k = 3; k < argc; k++)
		{
			AntSim::FoundingTube t; TubeView v;
			AntSim::YearSettings ys;
			t.Init(ys, 1, 1000);
			const float days = (float)std::atof(argv[k]);
			while (t.Days < days) { t.Advance(0.05f); v.Update(t, 1.0f / 30.0f); }
			for (int i = 0; i < 120; i++) v.Update(t, 1.0f / 30.0f);
			AntVis::PoseFrame p;
			const float3 cam(7.7f, 4.6f, -16.3f);
			v.Draw(p, cam);
			FILE* f = std::fopen((dir + "/glas_" + argv[k] + ".json").c_str(), "w");
			std::fprintf(f, "{\"cam\":[%g,%g,%g,6.6,-0.1,0],\"fov\":36,\"focus\":17,\"blur\":0.5,\"black\":0,\"textAlpha\":0,", cam.x, cam.y, cam.z);
			Ants(f, p);
			std::fprintf(f, "}");
			std::fclose(f);
			std::printf("Tag %g: %d Eier, %d Larven, %d Puppen, %d Arbeiterinnen\n", days, t.Colony.Count(1), t.Colony.Count(2), t.Colony.Count(3), t.Workers());
		}
		return 0;
	}
	if (what == "pruefen")
	{
		int bad = 0;
		Film film; Frame fr;
		float worstStep = 0, worstAt = 0, slowAt = 0, underAt = 0; float3 last; double worstMs = 0, sum = 0; int frames = 0, most = 0, under = 0, nan = 0, camIn = 0;
		bool hadLast = false;
		std::vector<double> times;
		for (float t = 0; t < Film::Duration(); t += 1.0f / 60.0f) // der Film rechnet in Schritten von 1/60 s
		{
			auto a = std::chrono::steady_clock::now();
			film.At(t, fr);
			const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
			if (frames > 0) { times.push_back(ms); if (ms > worstMs) { worstMs = ms; slowAt = t; } sum += ms; }
			frames++;
			most = std::max(most, fr.ants.Total());
			for (int k = 0; k < (int)AntVis::Part::Count; k++)
				for (const AntVis::Inst& i : fr.ants.list[k]) if (!(std::isfinite(i.pos.x + i.pos.y + i.pos.z + i.fwd.x + i.up.x + i.scale.x))) nan++;
			const auto& qh = fr.ants.list[(int)AntVis::Part::QueenHead];
			(void)qh;
			if (fr.cam.pos.y < Film::Ground(fr.cam.pos.x, fr.cam.pos.z) + 0.25f) camIn++;
			// Kamera darf zwischen zwei Bildern nicht springen (außer beim Schnitt)
			if (hadLast && !fr.cut) { const float d = m::distance(fr.cam.pos, last); if (d > worstStep) { worstStep = d; worstAt = t; } }
			last = fr.cam.pos; hadLast = true;
			for (int k = 0; k < 2; k++)
				for (const AntVis::Inst& i : fr.ants.list[k == 0 ? (int)AntVis::Part::Mesosoma : (int)AntVis::Part::QueenMesosoma])
					if (std::min(m::length(float2(i.pos.x, i.pos.z)), m::length(float2(i.pos.x + 2.7f, i.pos.z - 1.7f))) > 1.1f && i.pos.y < Film::Ground(i.pos.x, i.pos.z) - 0.05f) { under++; underAt = t; }
		}
		// Rücksprung (Überspringen und neu ansehen) muss dasselbe Bild geben
		Frame a, b; Film f1, f2;
		f1.At(30, a); f1.At(20, a); f2.At(20, b);
		const bool same = m::distance(a.cam.pos, b.cam.pos) < 1e-3f && a.ants.Total() == b.ants.Total();
		auto Check = [&](const char* n, bool ok, double v) { if (!ok) bad++; std::printf("%-52s %10.3f  %s\n", n, v, ok ? "ok" : "DANEBEN"); };
		Check("ungültige Lagen", nan == 0, nan);
		Check("Körper unter dem Boden (außer im Nesteingang)", under == 0, under);
		if (under) std::printf("   zuletzt bei %.2f s\n", underAt);
		Check("Kamera im Boden (Bilder)", camIn == 0, camIn);
		Check("größter Kamerasprung ohne Schnitt (cm)", worstStep < 0.6f, worstStep);
		std::printf("   bei %.2f s\n", worstAt);
		std::sort(times.begin(), times.end());
		const double usual = times[times.size() * 99 / 100]; // einzelne Ausreißer kommen vom Rechner, nicht vom Film
		Check("Rechenzeit, 99 von 100 Bildern (ms)", usual < 5.0, usual);
		std::printf("   langsamstes Bild %.1f ms bei %.2f s\n", worstMs, slowAt);
		Check("Rechenzeit je Bild, Mittel (ms)", sum / frames < 3.0, sum / frames);
		Check("Teile höchstens", most < 6500, most);   // seit den feineren Ameisen aus PR 248 gut 6100
		Check("Zurückspringen gibt dasselbe Bild", same, same);
		return bad ? 3 : 0;
	}
	return 2;
}
