using System;
using System.IO;
using System.IO.Compression;

namespace ColonyLab
{
    /// <summary>Einfaches RGB-Bild mit PNG-Ausgabe und Mini-Schrift (ohne externe Bibliotheken).</summary>
    public sealed class Img
    {
        public readonly int W, H;
        public readonly byte[] Px; // RGB

        public Img(int w, int h, uint bg = 0x202020)
        {
            W = w; H = h; Px = new byte[w * h * 3];
            Fill(0, 0, w, h, bg);
        }

        public void Set(int x, int y, uint rgb)
        {
            if ((uint)x >= (uint)W || (uint)y >= (uint)H) return;
            int i = (y * W + x) * 3;
            Px[i] = (byte)(rgb >> 16); Px[i + 1] = (byte)(rgb >> 8); Px[i + 2] = (byte)rgb;
        }

        public uint Get(int x, int y)
        {
            int i = (y * W + x) * 3;
            return (uint)(Px[i] << 16 | Px[i + 1] << 8 | Px[i + 2]);
        }

        public void Fill(int x0, int y0, int w, int h, uint rgb)
        {
            for (int y = y0; y < y0 + h; y++)
            for (int x = x0; x < x0 + w; x++) Set(x, y, rgb);
        }

        public void Rect(int x0, int y0, int w, int h, uint rgb)
        {
            for (int x = x0; x < x0 + w; x++) { Set(x, y0, rgb); Set(x, y0 + h - 1, rgb); }
            for (int y = y0; y < y0 + h; y++) { Set(x0, y, rgb); Set(x0 + w - 1, y, rgb); }
        }

        public void Line(int x0, int y0, int x1, int y1, uint rgb)
        {
            int dx = Math.Abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -Math.Abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
            while (true)
            {
                Set(x0, y0, rgb);
                if (x0 == x1 && y0 == y1) break;
                int e2 = 2 * err;
                if (e2 >= dy) { err += dy; x0 += sx; }
                if (e2 <= dx) { err += dx; y0 += sy; }
            }
        }

        public void Blit(Img src, int dx, int dy, int scale = 1)
        {
            for (int y = 0; y < src.H * scale; y++)
            for (int x = 0; x < src.W * scale; x++)
                Set(dx + x, dy + y, src.Get(x / scale, y / scale));
        }

        public Img Scaled(int s)
        {
            var o = new Img(W * s, H * s);
            o.Blit(this, 0, 0, s);
            return o;
        }

        // ---- Schrift: 5x7 Pixel, Großbuchstaben, Ziffern, ein paar Zeichen. Umlaute werden ersetzt. ----
        public void Text(int x, int y, string s, uint rgb, int scale = 2)
        {
            s = s.ToUpperInvariant().Replace("Ä", "AE").Replace("Ö", "OE").Replace("Ü", "UE").Replace("ß", "SS").Replace("±", "+-").Replace('–', '-').Replace('—', '-').Replace('≥', '>').Replace('≤', '<').Replace('~', '~').Replace('²', '2').Replace('³', '3');
            int cx = x;
            foreach (char ch in s)
            {
                if (ch == '\n') { y += 9 * scale; cx = x; continue; }
                var g = Font.Glyph(ch);
                for (int r = 0; r < 7; r++)
                for (int c = 0; c < 5; c++)
                    if ((g[r] >> (4 - c) & 1) != 0)
                        Fill(cx + c * scale, y + r * scale, scale, scale, rgb);
                cx += 6 * scale;
            }
        }

        public static int TextWidth(string s, int scale = 2) => s.Length * 6 * scale;

        public void Save(string path)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(path)));
            using var fs = File.Create(path);
            fs.Write(new byte[] { 137, 80, 78, 71, 13, 10, 26, 10 });
            var ihdr = new byte[13];
            BE(ihdr, 0, (uint)W); BE(ihdr, 4, (uint)H);
            ihdr[8] = 8; ihdr[9] = 2; // 8 bit RGB
            Chunk(fs, "IHDR", ihdr);
            using (var ms = new MemoryStream())
            {
                using (var z = new ZLibStream(ms, CompressionLevel.Optimal, true))
                {
                    var row = new byte[W * 3 + 1];
                    for (int y = 0; y < H; y++)
                    {
                        row[0] = 0;
                        Buffer.BlockCopy(Px, y * W * 3, row, 1, W * 3);
                        z.Write(row, 0, row.Length);
                    }
                }
                Chunk(fs, "IDAT", ms.ToArray());
            }
            Chunk(fs, "IEND", Array.Empty<byte>());
        }

        static void BE(byte[] b, int o, uint v) { b[o] = (byte)(v >> 24); b[o + 1] = (byte)(v >> 16); b[o + 2] = (byte)(v >> 8); b[o + 3] = (byte)v; }

        static void Chunk(Stream s, string type, byte[] data)
        {
            var len = new byte[4]; BE(len, 0, (uint)data.Length); s.Write(len);
            var t = System.Text.Encoding.ASCII.GetBytes(type);
            s.Write(t); s.Write(data);
            uint crc = Crc(t, 0xFFFFFFFFu); crc = Crc(data, crc) ^ 0xFFFFFFFFu;
            var c = new byte[4]; BE(c, 0, crc); s.Write(c);
        }

        static uint[] crcTable;
        static uint Crc(byte[] d, uint c)
        {
            if (crcTable == null)
            {
                crcTable = new uint[256];
                for (uint n = 0; n < 256; n++)
                {
                    uint k = n;
                    for (int j = 0; j < 8; j++) k = (k & 1) != 0 ? 0xEDB88320u ^ (k >> 1) : k >> 1;
                    crcTable[n] = k;
                }
            }
            foreach (byte b in d) c = crcTable[(c ^ b) & 0xFF] ^ (c >> 8);
            return c;
        }

        public static uint Lerp(uint a, uint b, float t)
        {
            t = Math.Clamp(t, 0f, 1f);
            int r = (int)((a >> 16 & 255) + ((b >> 16 & 255) - (int)(a >> 16 & 255)) * t);
            int g = (int)((a >> 8 & 255) + ((b >> 8 & 255) - (int)(a >> 8 & 255)) * t);
            int bl = (int)((a & 255) + ((b & 255) - (int)(a & 255)) * t);
            return (uint)(r << 16 | g << 8 | bl);
        }

        public static uint Mul(uint a, float f)
        {
            f = Math.Max(0f, f);
            int r = Math.Min(255, (int)((a >> 16 & 255) * f)), g = Math.Min(255, (int)((a >> 8 & 255) * f)), b = Math.Min(255, (int)((a & 255) * f));
            return (uint)(r << 16 | g << 8 | b);
        }
    }

    static class Font
    {
        static readonly System.Collections.Generic.Dictionary<char, byte[]> map = Build();

        public static byte[] Glyph(char c) => map.TryGetValue(c, out var g) ? g : map['?'];

        static System.Collections.Generic.Dictionary<char, byte[]> Build()
        {
            var d = new System.Collections.Generic.Dictionary<char, byte[]>();
            void A(char c, params byte[] rows) => d[c] = rows;
            A(' ', 0, 0, 0, 0, 0, 0, 0);
            A('A', 14, 17, 17, 31, 17, 17, 17); A('B', 30, 17, 17, 30, 17, 17, 30); A('C', 14, 17, 16, 16, 16, 17, 14);
            A('D', 30, 17, 17, 17, 17, 17, 30); A('E', 31, 16, 16, 30, 16, 16, 31); A('F', 31, 16, 16, 30, 16, 16, 16);
            A('G', 14, 17, 16, 23, 17, 17, 15); A('H', 17, 17, 17, 31, 17, 17, 17); A('I', 14, 4, 4, 4, 4, 4, 14);
            A('J', 7, 2, 2, 2, 2, 18, 12); A('K', 17, 18, 20, 24, 20, 18, 17); A('L', 16, 16, 16, 16, 16, 16, 31);
            A('M', 17, 27, 21, 21, 17, 17, 17); A('N', 17, 17, 25, 21, 19, 17, 17); A('O', 14, 17, 17, 17, 17, 17, 14);
            A('P', 30, 17, 17, 30, 16, 16, 16); A('Q', 14, 17, 17, 17, 21, 18, 13); A('R', 30, 17, 17, 30, 20, 18, 17);
            A('S', 15, 16, 16, 14, 1, 1, 30); A('T', 31, 4, 4, 4, 4, 4, 4); A('U', 17, 17, 17, 17, 17, 17, 14);
            A('V', 17, 17, 17, 17, 17, 10, 4); A('W', 17, 17, 17, 21, 21, 21, 10); A('X', 17, 17, 10, 4, 10, 17, 17);
            A('Y', 17, 17, 10, 4, 4, 4, 4); A('Z', 31, 1, 2, 4, 8, 16, 31);
            A('0', 14, 17, 19, 21, 25, 17, 14); A('1', 4, 12, 4, 4, 4, 4, 14); A('2', 14, 17, 1, 2, 4, 8, 31);
            A('3', 31, 2, 4, 2, 1, 17, 14); A('4', 2, 6, 10, 18, 31, 2, 2); A('5', 31, 16, 30, 1, 1, 17, 14);
            A('6', 6, 8, 16, 30, 17, 17, 14); A('7', 31, 1, 2, 4, 8, 8, 8); A('8', 14, 17, 17, 14, 17, 17, 14);
            A('9', 14, 17, 17, 15, 1, 2, 12);
            A('.', 0, 0, 0, 0, 0, 12, 12); A(',', 0, 0, 0, 0, 12, 4, 8); A(':', 0, 12, 12, 0, 12, 12, 0);
            A('-', 0, 0, 0, 31, 0, 0, 0); A('+', 0, 4, 4, 31, 4, 4, 0); A('/', 1, 1, 2, 4, 8, 16, 16);
            A('(', 2, 4, 8, 8, 8, 4, 2); A(')', 8, 4, 2, 2, 2, 4, 8); A('%', 24, 25, 2, 4, 8, 19, 3);
            A('=', 0, 0, 31, 0, 31, 0, 0); A('?', 14, 17, 1, 2, 4, 0, 4); A('!', 4, 4, 4, 4, 4, 0, 4);
            A('#', 10, 10, 31, 10, 31, 10, 10); A('>', 8, 4, 2, 1, 2, 4, 8); A('<', 2, 4, 8, 16, 8, 4, 2);
            A('_', 0, 0, 0, 0, 0, 0, 31); A('*', 0, 4, 21, 14, 21, 4, 0); A('³', 12, 2, 4, 2, 12, 0, 0); A('²', 12, 2, 4, 8, 14, 0, 0);
            A('X', 17, 17, 10, 4, 10, 17, 17); A('|', 4, 4, 4, 4, 4, 4, 4); A('[', 14, 8, 8, 8, 8, 8, 14); A(']', 14, 2, 2, 2, 2, 2, 14); A('~', 0, 0, 8, 21, 2, 0, 0); A('\'', 4, 4, 0, 0, 0, 0, 0);
            return d;
        }
    }
}
