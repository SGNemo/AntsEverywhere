// Spielstand schreiben und lesen (siehe SaveGame.h).
//
// Datei: "ANTSAVE\n", Länge des Kopfes, Kopf (Zeilen "schlüssel=wert"), Prüfsumme des Kopfes, Verzeichnis und Daten,
// Prüfsumme über alles. Zahlen little-endian. Jedes Feld ist ein Eintrag "Pfad" (z. B. Ants.Ants) mit einer oder mehreren
// Spalten: Structs liegen spaltenweise (ein Name je Feld), damit neue oder weggefallene Felder nichts verschieben.
// Spalten sind in Blöcke zu 4 KB geteilt; Blöcke mit lauter gleichen Werten (Luft, kein Duft) kosten nur 8 Bytes.
#include "antsim/SaveGame.h"
#include "antsim/SimWorld.h"
#include "antsim/SettingsTable.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <new>

namespace AntSim
{
    namespace
    {
        constexpr char Magic[8] = {'A', 'N', 'T', 'S', 'A', 'V', 'E', '\n'};
        constexpr size_t BlockBytes = 4096;
        constexpr size_t SegmentBytes = 1 << 18;

        size_t Least(size_t a, size_t b) { return a < b ? a : b; }

        // ---------------------------------------------------------------- Datentypen
        enum : byte { TU8, TI8, TU16, TI32, TU32, TF32, TF64, TI64, TypeCount };
        constexpr size_t TypeSize[TypeCount] = {1, 1, 2, 4, 4, 4, 8, 8};

        template <typename T> struct Leaf { static constexpr bool Is = false; };
#define ANT_LEAF(T, K, N) template <> struct Leaf<T> { static constexpr bool Is = true; static constexpr byte Type = K; static constexpr byte Comps = N; \
        static_assert(sizeof(T) == TypeSize[K] * N, "Größe passt nicht"); }
        ANT_LEAF(bool, TU8, 1); ANT_LEAF(byte, TU8, 1); ANT_LEAF(signed char, TI8, 1); ANT_LEAF(ushort, TU16, 1);
        ANT_LEAF(int, TI32, 1); ANT_LEAF(uint, TU32, 1); ANT_LEAF(float, TF32, 1); ANT_LEAF(double, TF64, 1);
        ANT_LEAF(long, sizeof(long) == 8 ? TI64 : TI32, 1); ANT_LEAF(long long, TI64, 1); // int64_t ist je nach System einer davon
        ANT_LEAF(int2, TI32, 2); ANT_LEAF(int3, TI32, 3); ANT_LEAF(int4, TI32, 4);
        ANT_LEAF(float2, TF32, 2); ANT_LEAF(float3, TF32, 3); ANT_LEAF(float4, TF32, 4);
        ANT_LEAF(Random, TU32, 1);
#undef ANT_LEAF

        /// Eine Spalte eines Structs: Name, Typ und Lage.
        struct Desc { std::string name; byte type = 0; byte comps = 1; size_t offset = 0; };

        // ---------------------------------------------------------------- Bytes
        struct Buffer // wie vector<byte>, aber ohne Nullen beim Anlegen
        {
            byte* data = nullptr;
            size_t size = 0;
            Buffer() = default;
            Buffer(const Buffer&) = delete;
            Buffer& operator=(const Buffer&) = delete;
            Buffer(Buffer&& o) noexcept : data(o.data), size(o.size) { o.data = nullptr; o.size = 0; }
            ~Buffer() { std::free(data); }
            void Alloc(size_t n) { std::free(data); data = n > 0 ? (byte*)std::malloc(n) : nullptr; size = n; }
        };

        void Put(std::vector<byte>& out, const void* p, size_t n) { const byte* b = (const byte*)p; out.insert(out.end(), b, b + n); }
        template <typename T> void PutNum(std::vector<byte>& out, T v) { Put(out, &v, sizeof v); }
        void PutText(std::vector<byte>& out, const std::string& s) { PutNum<ushort>(out, (ushort)s.size()); Put(out, s.data(), s.size()); }

        struct Input // liest nie über das Ende hinaus: danach bleibt ok falsch und alles 0
        {
            const byte* p = nullptr;
            const byte* end = nullptr;
            bool ok = true;
            const byte* Take(size_t n)
            {
                if (!ok || (size_t)(end - p) < n) { ok = false; return nullptr; }
                const byte* r = p; p += n; return r;
            }
            template <typename T> T Num() { T v{}; if (const byte* b = Take(sizeof v)) std::memcpy(&v, b, sizeof v); return v; }
            std::string Text() { size_t n = Num<ushort>(); const byte* b = Take(n); return b ? std::string((const char*)b, n) : std::string(); }
        };

        uint64_t Hash(const byte* p, size_t n)
        {
            uint64_t h = 0x9E3779B97F4A7C15ull ^ (uint64_t)n;
            for (; n >= 8; p += 8, n -= 8) { uint64_t v; std::memcpy(&v, p, 8); h = (h ^ v) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
            for (; n > 0; p++, n--) { h = (h ^ *p) * 0x100000001B3ull; h ^= h >> 32; }
            return h;
        }

        // ---------------------------------------------------------------- Verdichten (Aufbau wie LZ4: Länge, Rohbytes, Abstand)
        void PutLength(std::vector<byte>& out, size_t n) { for (; n >= 255; n -= 255) out.push_back(255); out.push_back((byte)n); }

        void PutSequence(std::vector<byte>& out, const byte* lit, size_t nLit, size_t offset, size_t match)
        {
            size_t m = match >= 4 ? match - 4 : 0;
            out.push_back((byte)((nLit < 15 ? nLit : 15) << 4 | (m < 15 ? m : 15)));
            if (nLit >= 15) PutLength(out, nLit - 15);
            Put(out, lit, nLit);
            if (match == 0) return; // letztes Stück: nur Rohbytes
            PutNum<ushort>(out, (ushort)offset);
            if (m >= 15) PutLength(out, m - 15);
        }

        void Compress(const byte* in, size_t n, std::vector<byte>& out)
        {
            std::vector<uint32_t> table((size_t)1 << 15, 0); // letzte Stelle + 1 je Hash von 4 Bytes
            size_t i = 0, lit = 0, miss = 0;
            while (i + 8 <= n)
            {
                uint32_t v; std::memcpy(&v, in + i, 4);
                uint32_t& slot = table[(v * 2654435761u) >> 17];
                size_t at = slot; slot = (uint32_t)i + 1;
                uint32_t u = ~v;
                if (at > 0 && i + 1 - at <= 65535) std::memcpy(&u, in + at - 1, 4);
                if (u != v) { i += 1 + (miss++ >> 6); continue; }
                size_t j = at - 1, len = 4;
                while (i + len < n && in[j + len] == in[i + len]) len++;
                PutSequence(out, in + lit, i - lit, i - j, len);
                i += len; lit = i; miss = 0;
            }
            PutSequence(out, in + lit, n - lit, 0, 0);
        }

        bool Decompress(const byte* in, size_t n, byte* out, size_t size)
        {
            Input s{in, in + n};
            size_t o = 0;
            auto length = [&](size_t base) { if (base < 15) return base; byte b; do { b = s.Num<byte>(); base += b; } while (b == 255 && s.ok); return base; };
            while (s.ok && s.p < s.end)
            {
                byte t = s.Num<byte>();
                size_t nLit = length(t >> 4);
                const byte* l = s.Take(nLit);
                if (!s.ok || nLit > size - o) return false;
                if (nLit > 0) std::memcpy(out + o, l, nLit);
                o += nLit;
                if (s.p == s.end) break;
                size_t offset = s.Num<ushort>(), len = length(t & 15) + 4;
                if (!s.ok || offset == 0 || offset > o || len > size - o) return false;
                for (size_t k = 0; k < len; k++, o++) out[o] = out[o - offset];
            }
            return s.ok && o == size;
        }

        /// Vor dem Verdichten: Unterschied zum Nachbarwert, dann nach Bytes sortiert (hohe Bytes sind fast immer 0).
        template <typename U> void Shuffle(const byte* in, byte* out, size_t n)
        {
            size_t c = n / sizeof(U); U last = 0;
            for (size_t i = 0; i < c; i++)
            {
                U v; std::memcpy(&v, in + i * sizeof(U), sizeof(U));
                U d = (U)(v - last); last = v;
                for (size_t b = 0; b < sizeof(U); b++) out[b * c + i] = (byte)(d >> (8 * b));
            }
        }
        template <typename U> void Unshuffle(const byte* in, byte* out, size_t n)
        {
            size_t c = n / sizeof(U); U last = 0;
            for (size_t i = 0; i < c; i++)
            {
                U d = 0;
                for (size_t b = 0; b < sizeof(U); b++) d = (U)(d | (U)((U)in[b * c + i] << (8 * b)));
                last = (U)(last + d);
                std::memcpy(out + i * sizeof(U), &last, sizeof(U));
            }
        }

        // ---------------------------------------------------------------- Spalten
        struct Column
        {
            std::string name;             // Feld im Struct, "" = das Array selbst
            byte type = 0, comps = 1;
            size_t bytes = 0;
            std::vector<byte> flat;       // je Block 1 = lauter gleiche 8 Bytes
            std::vector<uint64_t> values; // dazu der Wert (0 bei den anderen)
            std::vector<uint32_t> at;     // je Block: Platz in raw (in Blöcken)
            Buffer raw;

            void Fill(const byte* src, size_t n)
            {
                bytes = n;
                int blocks = (int)((n + BlockBytes - 1) / BlockBytes);
                flat.assign((size_t)blocks, 0); values.assign((size_t)blocks, 0); at.assign((size_t)blocks, 0);
                auto each = [&](const std::function<void(int, int)>& f) {
                    if (blocks < 64) f(0, blocks); else Jobs::ParallelFor(blocks, 64, f);
                };
                each([&](int a, int b) {
                    for (int k = a; k < b; k++)
                    {
                        const byte* p = src + (size_t)k * BlockBytes;
                        size_t len = Least(BlockBytes, n - (size_t)k * BlockBytes);
                        if (len < 16 || std::memcmp(p, p + 8, len - 8) != 0) continue;
                        flat[(size_t)k] = 1; std::memcpy(&values[(size_t)k], p, 8);
                    }
                });
                uint32_t used = 0;
                size_t rawBytes = 0;
                for (int k = 0; k < blocks; k++)
                    if (!flat[(size_t)k]) { at[(size_t)k] = used++; rawBytes += Least(BlockBytes, n - (size_t)k * BlockBytes); }
                raw.Alloc(rawBytes);
                each([&](int a, int b) {
                    for (int k = a; k < b; k++)
                        if (!flat[(size_t)k]) std::memcpy(raw.data + (size_t)at[(size_t)k] * BlockBytes, src + (size_t)k * BlockBytes, Least(BlockBytes, n - (size_t)k * BlockBytes));
                });
            }

            void Filter(const byte* in, byte* out, size_t n, bool back) const
            {
                switch (TypeSize[type])
                {
                    case 2: back ? Unshuffle<ushort>(in, out, n) : Shuffle<ushort>(in, out, n); break;
                    case 4: back ? Unshuffle<uint32_t>(in, out, n) : Shuffle<uint32_t>(in, out, n); break;
                    case 8: back ? Unshuffle<uint64_t>(in, out, n) : Shuffle<uint64_t>(in, out, n); break;
                    default: std::memcpy(out, in, n);
                }
            }

            void Write(std::vector<byte>& out) const
            {
                PutText(out, name); out.push_back(type); out.push_back(comps); PutNum<uint64_t>(out, bytes);
                // Blockliste und Werte gleicher Blöcke, dann der Rest gefiltert
                std::vector<byte> list(flat);
                for (size_t k = 0; k < flat.size(); k++) if (flat[k]) PutNum(list, values[k]);
                PutNum<uint32_t>(out, (uint32_t)list.size());
                Pack(list.data(), list.size(), out);
                Buffer f; f.Alloc(raw.size);
                for (size_t p = 0; p < raw.size; p += BlockBytes) Filter(raw.data + p, f.data + p, Least(BlockBytes, raw.size - p), false);
                Pack(f.data, f.size, out);
            }
            static void Pack(const byte* p, size_t n, std::vector<byte>& out)
            {
                std::vector<byte> c;
                for (size_t a = 0; a < n; a += SegmentBytes)
                {
                    size_t len = Least(SegmentBytes, n - a);
                    c.clear(); Compress(p + a, len, c);
                    bool small = c.size() < len;
                    PutNum<uint32_t>(out, (uint32_t)(small ? c.size() : len));
                    Put(out, small ? c.data() : p + a, small ? c.size() : len);
                }
            }

            /// Nur Lage merken, entpackt wird erst, wenn die Spalte gebraucht wird.
            bool Read(Input& in)
            {
                name = in.Text(); type = in.Num<byte>(); comps = in.Num<byte>(); bytes = (size_t)in.Num<uint64_t>();
                listBytes = in.Num<uint32_t>();
                if (!in.ok || type >= TypeCount || comps < 1 || comps > 4 || bytes > ((size_t)1 << 34)) return false;
                size_t blocks = (bytes + BlockBytes - 1) / BlockBytes;
                std::vector<byte> list(listBytes);
                if (listBytes < blocks || listBytes > blocks * 9 || !Unpack(in, list.data(), listBytes)) return false;
                flat.assign(list.begin(), list.begin() + (long)blocks);
                values.assign(blocks, 0);
                size_t v = blocks, rawBytes = 0;
                for (size_t k = 0; k < blocks; k++)
                {
                    if (!flat[k]) { rawBytes += Least(BlockBytes, bytes - k * BlockBytes); continue; }
                    if (v + 8 > listBytes) return false;
                    std::memcpy(&values[k], list.data() + v, 8); v += 8;
                }
                raw.size = rawBytes; // nur die Größe, die Daten kommen in Expand
                packed = in.p;
                for (size_t a = 0; a < rawBytes; a += SegmentBytes) in.Take(in.Num<uint32_t>());
                packedEnd = in.p;
                return in.ok;
            }
            static bool Unpack(Input& in, byte* out, size_t n)
            {
                for (size_t a = 0; a < n; a += SegmentBytes)
                {
                    size_t len = Least(SegmentBytes, n - a), c = in.Num<uint32_t>();
                    const byte* b = in.Take(c);
                    if (!b) return false;
                    if (c == len) std::memcpy(out + a, b, len);
                    else if (!Decompress(b, c, out + a, len)) return false;
                }
                return in.ok;
            }
            bool Expand(Buffer& out) const
            {
                Buffer f; f.Alloc(raw.size);
                Input in{packed, packedEnd};
                if (!Unpack(in, f.data, f.size)) return false;
                out.Alloc(bytes);
                size_t p = 0;
                for (size_t k = 0; k < flat.size(); k++)
                {
                    byte* to = out.data + k * BlockBytes;
                    size_t len = Least(BlockBytes, bytes - k * BlockBytes);
                    if (flat[k]) for (size_t i = 0; i < len; i++) to[i] = ((const byte*)&values[k])[i & 7];
                    else { Filter(f.data + p, to, len, true); p += len; }
                }
                return true;
            }
            size_t listBytes = 0;
            const byte* packed = nullptr;
            const byte* packedEnd = nullptr;
        };

        /// Ein Feld der Welt. count = Zahl der Elemente, −1 = Array war nicht angelegt.
        struct Record { std::string path; int64_t count = 0; std::vector<Column> columns; };

        double Number(const byte* p, byte type)
        {
            switch (type)
            {
                case TU8: return *p;
                case TI8: return *(const signed char*)p;
                case TU16: { ushort v; std::memcpy(&v, p, 2); return v; }
                case TI32: { int v; std::memcpy(&v, p, 4); return v; }
                case TU32: { uint v; std::memcpy(&v, p, 4); return v; }
                case TF32: { float v; std::memcpy(&v, p, 4); return v; }
                case TF64: { double v; std::memcpy(&v, p, 8); return v; }
                default: { int64_t v; std::memcpy(&v, p, 8); return (double)v; }
            }
        }
        /// Feldtyp hat sich seit dem Speichern geändert: Wert umrechnen, auf den Bereich des neuen Typs begrenzt.
        void SetNumber(byte* p, byte type, double d)
        {
            auto whole = [&](double lo, double hi) { return d != d ? 0.0 : d < lo ? lo : d > hi ? hi : d; };
            switch (type)
            {
                case TU8: *p = (byte)whole(0, 255); break;
                case TI8: *(signed char*)p = (signed char)whole(-128, 127); break;
                case TU16: { ushort v = (ushort)whole(0, 65535); std::memcpy(p, &v, 2); break; }
                case TI32: { int v = (int)whole(-2147483648.0, 2147483647.0); std::memcpy(p, &v, 4); break; }
                case TU32: { uint v = (uint)whole(0, 4294967295.0); std::memcpy(p, &v, 4); break; }
                case TF32: { float v = (float)d; std::memcpy(p, &v, 4); break; }
                case TF64: std::memcpy(p, &d, 8); break;
                default: { int64_t v = (int64_t)whole(-9e18, 9e18); std::memcpy(p, &v, 8); }
            }
        }
        template <size_t N> void GatherN(byte* to, const byte* from, size_t stride, size_t n) { for (size_t i = 0; i < n; i++) std::memcpy(to + i * N, from + i * stride, N); }
        void Gather(byte* to, const byte* from, size_t stride, size_t size, size_t n)
        {
            switch (size)
            {
                case 1: GatherN<1>(to, from, stride, n); break;
                case 4: GatherN<4>(to, from, stride, n); break;
                case 12: GatherN<12>(to, from, stride, n); break;
                default: for (size_t i = 0; i < n; i++) std::memcpy(to + i * size, from + i * stride, size);
            }
        }
    }

    // -------------------------------------------------------------------- Rundgang durch alle Felder
    /// Walk(Objekt, Besucher) ruft v("name", feld) für jedes gespeicherte Feld auf (erzeugt, darf an private Felder).
    struct SaveAccess
    {
#include "SaveFields.inl"
    };

    namespace
    {
        /// Spalten eines Structs, das in einem Array liegt.
        struct Describe
        {
            const char* base;
            std::vector<Desc>& out;
            std::string prefix;
            template <typename T> void operator()(const char* name, T& x)
            {
                if constexpr (Leaf<T>::Is) out.push_back({prefix + name, Leaf<T>::Type, Leaf<T>::Comps, (size_t)((const char*)&x - base)});
                else { Describe d{base, out, prefix + name + "."}; SaveAccess::Walk(x, d); }
            }
            template <typename T, size_t N> void operator()(const char* name, T (&x)[N])
            {
                for (size_t i = 0; i < N; i++) (*this)((std::string(name) + std::to_string(i)).c_str(), x[i]);
            }
        };
        template <typename T> std::vector<Desc> Columns()
        {
            std::vector<Desc> d;
            if constexpr (Leaf<T>::Is) d.push_back({"", Leaf<T>::Type, Leaf<T>::Comps, 0});
            else { T sample{}; Describe v{(const char*)&sample, d, ""}; SaveAccess::Walk(sample, v); }
            return d;
        }

        /// Gemeinsamer Teil: Pfade bilden, Structs und C-Arrays aufteilen. D bekommt nur noch Array(pfad, ...) und Value(pfad, ...).
        template <typename D> struct Visitor
        {
            std::string path;
            template <typename T> void operator()(const char* name, NativeArray<T>& a) { static_cast<D*>(this)->Native(path + name, a); }
            template <typename T> void operator()(const char* name, std::vector<T>& a) { static_cast<D*>(this)->Vector(path + name, a); }
            template <typename T, size_t N> void operator()(const char* name, T (&x)[N])
            {
                for (size_t i = 0; i < N; i++) (*this)((std::string(name) + std::to_string(i)).c_str(), x[i]);
            }
            template <typename T> void operator()(const char* name, T& x)
            {
                if constexpr (Leaf<T>::Is) static_cast<D*>(this)->Value(path + name, x);
                else
                {
                    size_t keep = path.size();
                    path += name; path += '.';
                    SaveAccess::Walk(x, *static_cast<D*>(this));
                    path.resize(keep);
                }
            }
        };

        struct Collect : Visitor<Collect>
        {
            std::vector<Record>& out;
            explicit Collect(std::vector<Record>& o) : out(o) {}

            template <typename T> void Add(const std::string& p, const T* data, int64_t n)
            {
                out.emplace_back();
                Record& r = out.back();
                r.path = p; r.count = n;
                if (n < 0) return;
                std::vector<Desc> cols = Columns<T>();
                r.columns.reserve(cols.size());
                Buffer tmp;
                for (const Desc& d : cols)
                {
                    r.columns.emplace_back();
                    Column& c = r.columns.back();
                    c.name = d.name; c.type = d.type; c.comps = d.comps;
                    size_t size = TypeSize[d.type] * d.comps, bytes = size * (size_t)n;
                    const byte* from = (const byte*)data + d.offset;
                    if (n > 0 && size != sizeof(T))
                    {
                        tmp.Alloc(bytes);
                        Gather(tmp.data, from, sizeof(T), size, (size_t)n);
                        from = tmp.data;
                    }
                    c.Fill(from, bytes);
                }
            }
            template <typename T> void Native(const std::string& p, NativeArray<T>& a) { Add(p, a.data, a.IsCreated() ? a.length : -1); }
            template <typename T> void Vector(const std::string& p, std::vector<T>& a) { Add(p, a.data(), (int64_t)a.size()); }
            template <typename T> void Value(const std::string& p, T& x) { Add(p, &x, 1); }
        };

        struct Restore : Visitor<Restore>
        {
            std::map<std::string, Record*> records;
            std::string* note = nullptr;
            bool ok = true;

            void Note(const std::string& s) { if (note) *note += s + "\n"; }
            Record* Find(const std::string& p)
            {
                auto it = records.find(p);
                if (it == records.end()) { Note("neu: " + p); return nullptr; }
                Record* r = it->second; records.erase(it);
                return r;
            }
            template <typename T> void Scatter(const Record& r, T* data)
            {
                if (r.count <= 0) return;
                for (const Desc& d : Columns<T>())
                {
                    const Column* c = nullptr;
                    for (const Column& k : r.columns) if (k.name == d.name) c = &k;
                    if (!c || c->comps != d.comps) { Note("neu: " + r.path + "." + d.name); continue; }
                    const size_t n = (size_t)r.count, from = TypeSize[c->type], size = TypeSize[d.type] * d.comps;
                    Buffer b;
                    if (c->bytes != n * from * c->comps || !c->Expand(b)) { ok = false; return; }
                    byte* to = (byte*)data + d.offset;
                    if (c->type != d.type)
                    {
                        Note("umgerechnet: " + r.path + "." + d.name);
                        for (size_t i = 0; i < n; i++)
                            for (size_t k = 0; k < d.comps; k++) SetNumber(to + i * sizeof(T) + k * TypeSize[d.type], d.type, Number(b.data + (i * d.comps + k) * from, c->type));
                    }
                    else if (size == sizeof(T)) std::memcpy(to, b.data, n * size);
                    else for (size_t i = 0; i < n; i++) std::memcpy(to + i * sizeof(T), b.data + i * size, size);
                }
                for (const Column& k : r.columns)
                {
                    bool used = false;
                    for (const Desc& d : Columns<T>()) used = used || d.name == k.name;
                    if (!used) Note("entfällt: " + r.path + "." + k.name);
                }
            }
            /// Länge: die größere von gespeichert und jetzt. So bleiben Zähler und Plätze da, die es erst seit einem Update gibt.
            template <typename T> void Native(const std::string& p, NativeArray<T>& a)
            {
                Record* r = Find(p);
                if (!r || r->count < 0) return;
                if (r->count > 0x7FFFFFFF) { ok = false; return; }
                if (r->count > a.length || !a.IsCreated())
                {
                    NativeArray<T> b((int)r->count);
                    if (!b.IsCreated()) return;
                    for (int i = 0; i < b.length; i++) if (i < a.length) b[i] = a[i]; else new (&b[i]) T();
                    a.Dispose();
                    a = b;
                }
                Scatter(*r, a.data);
            }
            template <typename T> void Vector(const std::string& p, std::vector<T>& a)
            {
                Record* r = Find(p);
                if (!r || r->count < 0) return;
                if (r->count > 0x7FFFFFFF) { ok = false; return; }
                a.resize((size_t)r->count);
                Scatter(*r, a.data());
            }
            template <typename T> void Value(const std::string& p, T& x)
            {
                Record* r = Find(p);
                if (r && r->count == 1) Scatter(*r, &x);
            }
        };

        /// Gelten immer aus dem Spielstand, auch wenn sie dem Standard entsprechen: Größe und Form der Welt.
        const char* const Structural[] = {
            "soil.cellSize", "soil.sizeX", "soil.sizeY", "soil.sizeZ", "soil.soilHeight", "soil.roundGlass",
            "ants.antCount", "ants.colonyGrows", "habitat.habitatOn", "year.yearOn", "year.colonyCanDie",
            "connect.connectSizeX", "connect.connectGap", "connect.connectTube", "connect.connectZ"};

        std::string OneLine(std::string s) { for (char& c : s) if (c == '\n' || c == '\r') c = ' '; return s; }

        std::string HeaderText(const SaveInfo& i)
        {
            char b[256];
            std::snprintf(b, sizeof b, "format=%d\nseed=%u\nday=%.6f\nworkers=%d\nbrood=%d\nqueen=%d\nconnected=%d\n",
                          SaveInfo::Format, i.seed, i.day, i.workers, i.brood, i.queenAlive ? 1 : 0, i.connected ? 1 : 0);
            std::string h = b;
            for (const auto& e : i.extra) h += "x." + OneLine(e.first) + "=" + OneLine(e.second) + "\n";
            for (const auto& e : i.settings) h += "s." + e.first + "=" + OneLine(e.second) + "\n";
            return h;
        }

        int ReadHeader(Input& in, SaveInfo& info)
        {
            const byte* m = in.Take(sizeof Magic);
            if (!m || std::memcmp(m, Magic, sizeof Magic) != 0) return SaveError::NotASave;
            uint32_t n = in.Num<uint32_t>();
            const byte* t = in.Take(n);
            uint64_t h = in.Num<uint64_t>();
            if (!in.ok || h != Hash(t, n)) return SaveError::Damaged;
            info = SaveInfo();
            const std::string s((const char*)t, n);
            for (size_t a = 0; a < s.size();)
            {
                size_t e = s.find('\n', a);
                if (e == std::string::npos) e = s.size();
                std::string line = s.substr(a, e - a);
                a = e + 1;
                size_t q = line.find('=');
                if (q == std::string::npos) continue;
                const std::string k = line.substr(0, q), v = line.substr(q + 1);
                if (k == "format") info.format = std::atoi(v.c_str());
                else if (k == "seed") info.seed = (uint)std::strtoul(v.c_str(), nullptr, 10);
                else if (k == "day") info.day = std::atof(v.c_str());
                else if (k == "workers") info.workers = std::atoi(v.c_str());
                else if (k == "brood") info.brood = std::atoi(v.c_str());
                else if (k == "queen") info.queenAlive = v != "0";
                else if (k == "connected") info.connected = v != "0";
                else if (k.compare(0, 2, "x.") == 0) info.extra.push_back({k.substr(2), v});
                else if (k.compare(0, 2, "s.") == 0) info.settings.push_back({k.substr(2), v});
            }
            return info.format < 1 ? SaveError::Damaged : info.format > SaveInfo::Format ? SaveError::TooNew : SaveError::None;
        }
    }

    // -------------------------------------------------------------------- Momentaufnahme
    struct SaveData { std::vector<Record> records; };

    SaveSnapshot::SaveSnapshot() : data(new SaveData()) {}
    SaveSnapshot::~SaveSnapshot() = default;

    void SaveSnapshot::Capture(SimWorld& w)
    {
        data->records.clear();
        Info = SaveInfo();
        if (!w.Initialized) return;
        Collect c(data->records);
        SaveAccess::Walk(w, c);

        Info.format = SaveInfo::Format;
        Info.seed = w.Seed;
        Info.day = w.Clock.day;
        const NativeArray<int>& s = w.Ants.Stats;
        Info.workers = s[AntStat::Hatched];
        Info.brood = s[AntStat::Eggs] + s[AntStat::Larvae] + s[AntStat::Pupae];
        Info.queenAlive = w.Year.QueenAlive();
        Info.connected = w.Soil.Grid.Connected();

        const SoilSettings soil0; const AntSettings ants0; const MotionSettings motion0;
        const SoilSettings& soil = *w.Soil.Settings;
        const AntSettings& ants = *w.Ants.Settings;
        const MotionSettings& motion = *w.Motion.Settings;
        std::string now, standard, err;
        for (const std::string& k : SettingNames())
        {
            if (!GetSetting(soil, ants, motion, k, now, err) || !GetSetting(soil0, ants0, motion0, k, standard, err)) continue;
            bool keep = now != standard;
            for (const char* f : Structural) keep = keep || k == f;
            if (keep) Info.settings.push_back({k, now});
        }
    }

    std::vector<byte> SaveSnapshot::Pack() const
    {
        std::vector<byte> out;
        out.reserve(Bytes() / 2 + 65536);
        const std::string h = HeaderText(Info);
        Put(out, Magic, sizeof Magic);
        PutNum<uint32_t>(out, (uint32_t)h.size());
        Put(out, h.data(), h.size());
        PutNum<uint64_t>(out, Hash((const byte*)h.data(), h.size()));
        PutNum<uint32_t>(out, (uint32_t)data->records.size());
        for (const Record& r : data->records)
        {
            PutText(out, r.path);
            PutNum<int64_t>(out, r.count);
            PutNum<ushort>(out, (ushort)r.columns.size());
            for (const Column& c : r.columns) c.Write(out);
        }
        PutNum<uint64_t>(out, Hash(out.data(), out.size()));
        return out;
    }

    size_t SaveSnapshot::Bytes() const
    {
        size_t n = 0;
        for (const Record& r : data->records) for (const Column& c : r.columns) n += c.raw.size + c.flat.size() * 13 + 64;
        return n;
    }

    std::string SaveSnapshot::Difference(const SaveSnapshot& o) const
    {
        const auto& a = data->records; const auto& b = o.data->records;
        if (a.size() != b.size()) return "Zahl der Felder";
        std::string out;
        int n = 0;
        auto add = [&](const std::string& t) { if (n++ < 8) out += (out.empty() ? "" : ", ") + t; };
        for (size_t i = 0; i < a.size(); i++)
        {
            const std::string& p = a[i].path;
            if (p != b[i].path) return p + " gegen " + b[i].path;
            // vorgerechnete Feuchte und "neu zeichnen": nach dem Laden absichtlich anders, ändern den Verlauf nicht
            if (p == "Soil.chunkWet" || p == "Soil.chunkResult" || p == "Soil.ChunkDirty") continue;
            if (a[i].count != b[i].count) { add(p + ": Länge " + std::to_string(a[i].count) + " gegen " + std::to_string(b[i].count)); continue; }
            for (size_t k = 0; k < a[i].columns.size(); k++)
            {
                const Column& x = a[i].columns[k]; const Column& y = b[i].columns[k];
                if (x.flat != y.flat || x.values != y.values || x.raw.size != y.raw.size || (x.raw.size > 0 && std::memcmp(x.raw.data, y.raw.data, x.raw.size) != 0))
                    add(p + (x.name.empty() ? "" : "." + x.name));
            }
        }
        return n > 8 ? out + " und " + std::to_string(n - 8) + " weitere" : out;
    }

    std::string SaveSnapshot::Invalid() const
    {
        std::string out;
        for (const Record& r : data->records)
            for (const Column& c : r.columns)
            {
                if (c.type != TF32 && c.type != TF64) continue;
                const size_t size = TypeSize[c.type];
                size_t bad = 0;
                auto scan = [&](const byte* p, size_t n) { for (size_t i = 0; i + size <= n; i += size) { const double v = Number(p + i, c.type); bad += v - v != 0.0; } };
                scan(c.raw.data, c.raw.size);
                for (size_t k = 0; k < c.flat.size(); k++) if (c.flat[k]) scan((const byte*)&c.values[k], 8);
                if (bad > 0) out += (out.empty() ? "" : ", ") + r.path + (c.name.empty() ? "" : "." + c.name) + " (" + std::to_string(bad) + ")";
            }
        return out;
    }

    // -------------------------------------------------------------------- Laden
    int SaveGame::ReadInfo(const byte* file, size_t size, SaveInfo& info)
    {
        Input in{file, file + size};
        return ReadHeader(in, info);
    }

    int SaveGame::Load(const byte* file, size_t size, SimWorld& w, SoilSettings* soil, AntSettings* ants, MotionSettings* motion, std::string* note)
    {
        w.Dispose();
        Input in{file, file + size};
        SaveInfo info;
        int e = ReadHeader(in, info);
        if (e != SaveError::None) return e;
        uint64_t h = 0;
        if (size < 8) return SaveError::Damaged;
        std::memcpy(&h, file + size - 8, 8);
        if (h != Hash(file, size - 8)) return SaveError::Damaged;
        in.end = file + size - 8;

        std::vector<Record> records(math::min(in.Num<uint32_t>(), 100000u));
        Restore back;
        back.note = note;
        for (Record& r : records)
        {
            r.path = in.Text(); r.count = in.Num<int64_t>();
            size_t n = in.Num<ushort>();
            for (size_t k = 0; k < n && in.ok; k++) { r.columns.emplace_back(); if (!r.columns.back().Read(in)) return SaveError::Damaged; }
            if (!in.ok) return SaveError::Damaged;
            back.records[r.path] = &r;
        }

        // Frische Welt mit denselben Maßen; danach überschreibt der Spielstand alle Felder, die er kennt
        for (const auto& s : info.settings)
        {
            std::string err;
            if (!ApplySetting(*soil, *ants, *motion, s.first, s.second, err)) back.Note("entfällt: Einstellung " + s.first);
        }
        const float skip = ants->year.startSkipDays;
        ants->year.startSkipDays = 0.0f; // Vorspulen spart man sich, der Stand kommt aus der Datei
        w.Init(soil, ants, info.seed, motion);
        ants->year.startSkipDays = skip;
        if (info.connected && !w.Soil.Grid.Connected()) w.AttachTerrarium();
        w.Step(1); // manches (Ernährung, Verkehr) legt sich erst im ersten Tick an und verbindet sich dort
        const int3 want = w.Soil.Grid.size;
        const int cells = w.Soil.Cells.Length();

        SaveAccess::Walk(w, back);
        for (const auto& r : back.records) back.Note("entfällt: " + r.first);
        const GridInfo& g = w.Soil.Grid;
        if (!back.ok) { w.Dispose(); return SaveError::Damaged; }
        if (math::any(g.size != want) || w.Soil.Cells.Length() != cells || math::any(w.Ants.grid.size != want)) { w.Dispose(); return SaveError::NoFit; }

        // Was nicht gespeichert wird, neu anlegen
        w.Initialized = true;
        w.RefreshParams();
        w.Ants.GaitSpeed = w.Motion.Speed;
        w.Ants.CrowdGrid = CrowdGrid::Create(g);
        w.Ants.Zones = TaskZones::Create(g);
        w.Ants.CrowdTouchedFor = nullptr; // Gedränge einmal ganz neu zählen
        for (int i = 0; i < w.Soil.chunkWet.Length(); i++) if (w.Soil.chunkWet[i] != 0) w.Soil.chunkWet[i] = 1; // Vorgerechnetes verwerfen
        for (int i = 0; i < w.Soil.ChunkDirty.Length(); i++) w.Soil.ChunkDirty[i] = 1; // alles neu zeichnen
        w.Habitat.AfterLoad();
        return SaveError::None;
    }
}
