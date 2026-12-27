// Bild vom Boden mit dem echten Material-Code (SAND_HLSL aus ae_aufbau.py), ohne Unreal: das Mesh aus dekoszene, der
// HLSL-Text nach GLSL übersetzt, eine Lampe von oben. Schatten und Deko fehlen, Farbe und Körnung stimmen.
// NATUR=1 = Umgebung Natur (Feuchte zum Beckenrand hin angeglichen), dazu GRUBE=0 = Nest auf Seite 0 geöffnet.
// Aufruf: node boden_bild.js SZENE ZIEL [Ansicht ...]     (Playwright mit Chromium nötig)
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const [szene, ziel, ...wahl] = process.argv.slice(2);
const AE = path.join(__dirname, '../../Unreal/AntsEverywhere/');
const py = fs.readFileSync(AE + 'Content/Python/ae_aufbau.py', 'utf8');
let c = py.match(/SAND_HLSL = r"""([\s\S]*?)"""/)[1]
  .replace('//KOERNCHEN', fs.readFileSync(AE + 'Content/Python/ae_deko.py', 'utf8').match(/KOERNCHEN_HLSL = r"""([\s\S]*?)"""/)[1]);
c = c.replace('rb * gr.y', '-rb * gr.y');   // hier ohne das Wenden beim Import
if (process.env.TAUSCH) for (const [a, b] of JSON.parse(process.env.TAUSCH)) { if (!c.includes(a)) throw Error('fehlt: ' + a); c = c.replace(a, b); }   // Versuche am Code, ohne ihn zu ändern
c = c.slice(c.indexOf('#endif') + 6).replace('#undef BTS', '').replace('#undef BTG', '').replace('#undef TREU', '').replace(/BTG\(/g, 'textureGrad(').replace(/BRANCH /g, '').replace(/frac\(/g, 'fract(').replace(/(float[23] [^;=]*?) = 0\.0, (\w+) = 0\.0;/g, (m, a, b) => `${a} = ${a.split(' ')[0]}(0.), ${b} = ${a.split(' ')[0]}(0.);`)
  .replace(/float3\(e & 1, \(e >> 1\) & 1, \(e >> 2\) & 1\)/g, 'vec3(e & 1, (e >> 1) & 1, (e >> 2) & 1)').replace(/lerp\(1\.0 - ku, ku, kc\)/, 'mix(1.0 - ku, ku, kc)').replace(/float2\((\w+) & 1, \1 >> 1\)/g, 'vec2($1 & 1, $1 >> 1)').replace('(gebiet + v)', '(gebiet + float(v))').replace(/float4\(k1 == (.*?)\)\)/g, 'vec4(k1 == $1))').replace(/float3 (gFarbe|deep)/g, 'float3 $1')
  .replace(/sincos\((.*), q\.x, q\.y\);/, 'q = float2(sin($1), cos($1));')
  .replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(').replace(/BTS\(/g, 'texture(')
  .replace(/ddx\(/g, 'dFdx(').replace(/ddy\(/g, 'dFdy(').replace('pow(an, Sharp)', 'pow(an, vec3(Sharp))').replace(/(\w+)\.xxx/g, 'vec3($1)')
  .replace(/max\(an, 0\.05\)/, 'max(an, vec3(0.05))').replace('stufe = 0.0', 'stufe = vec2(0.)').replace('31.7 * (o + 1)', '31.7 * float(o + 1)');
const erde = JSON.parse(fs.readFileSync(szene + "/szene.json")).erde || 12, hoch = erde - 12;   // Ansichten sind für 12 cm Erde notiert
const lampe = process.env.LAMPE || "-9., -5., 30.";          // LAMPE="-30.,-18.,28." = flaches Licht wie abends
const wand = fs.existsSync(szene + '/wand.json') ? JSON.parse(fs.readFileSync(szene + '/wand.json', 'utf8')) : null;   // aus nestlab zeigen
const FS = `#version 300 es
#define LAMPE (vec3(${lampe}) + vec3(0., 0., ${hoch.toFixed(3)}))
precision highp float;
#define PIXELSHADER 1
#define RAYHITGROUPSHADER 0
#define COMPUTESHADER 0
#define Oben ${erde.toFixed(3)}
#define Rand vec4(${wand ? wand.rand.map(x => x.toFixed(3)) : '-6., 6., -10., 10.'})
#define Blick normalize(kam - P)
#define Grube ${process.env.GRUBE ? Number(process.env.GRUBE).toFixed(1) : '-1.'}
#define KanteA vec4(${wand ? wand.kante.slice(0, 4).map(x => x.toFixed(3)) : 'Oben'})
#define KanteB vec4(${wand ? wand.kante.slice(4).map(x => x.toFixed(3)) : 'Oben'})
#define RandAn ${process.env.NATUR ? '1.' : '0.'}
in vec3 vP; in vec3 vN; in vec2 vW; out vec4 o; uniform vec3 kam;
uniform sampler2D DetA, DetN, DetARM, Mac, FeinA, FeinN, WandA, WandN;
float sat(float x){return clamp(x,0.,1.);} vec3 sat(vec3 x){return clamp(x,0.,1.);} vec2 sat(vec2 x){return clamp(x,0.,1.);}
vec3 F(vec3 P, vec3 N, vec2 W, float Hell, inout vec3 NormalWS, inout float Rough, inout float AO){${c}}
void main(){ vec3 n; float r, ao; vec3 a = F(vP, normalize(vN), vW, 1., n, r, ao);
 vec3 V = normalize(kam - vP), L = normalize(LAMPE - vP), H = normalize(V + L); float al = r * r, nh = max(dot(n, H), 0.);
 float D = al * al / max(3.14159 * pow(nh * nh * (al * al - 1.) + 1., 2.), 1e-5), nl = max(dot(n, L), 0.);
 vec3 col = a * (nl * vec3(3.1, 2.75, 2.3) + ao * mix(vec3(.45, .40, .36), vec3(.75, .78, .85), .5 + .5 * n.z)) + .02 * D * nl * .25 * vec3(3.1, 2.8, 2.4);
 col = col * (2.51 * col + .03) / (col * (2.43 * col + .59) + .14); o = vec4(pow(col, vec3(1. / 2.2)), 1.); }`;
const VS = `#version 300 es
in vec3 p; in vec3 n; in vec2 w; uniform mat4 M; out vec3 vP; out vec3 vN; out vec2 vW;
void main(){ vP = p.zxy; vN = n.zxy; vW = w; gl_Position = M * vec4(vP, 1.); }`;
// Kamera, Ziel (Unreal: hinten, rechts, oben; cm), Bildhöhe in cm am Ziel
const SICHT = { natur: [[-60, 0, 4], [-6, 0, -2], 34], kante: [[-30, -10, -7.5], [-6, -10, -7.5], 5], vorne: [[-46, 0, 3], [-6, 0, 2.5], 24], schraeg: [[-19, -9, 21], [-2, -1, 11], 9], nah: [[-6.5, 2, 14.5], [-3.5, 2.8, 11.6], 2.4],
  ameise: [[-4.2, 1.2, 12.9], [-3.4, 1.5, 11.75], .75], schacht: [[-9, -.8, 9.5], [-6, -.8, 9.5], 2.2], scheibe: [[-8.5, 4, 6.5], [-6, 4, 6.5], 1.6],
  makro: [[-4.2, 1.2, 12.9], [-3.4, 1.5, 11.75], .4], glas: [[-8.5, 4, 6.5], [-6, 4, 6.5], .6] };
if (process.env.SICHT) SICHT.eigen = JSON.parse(process.env.SICHT);   // SICHT="[[Kamera],[Ziel],Höhe]" und Ansicht "eigen"
const b64 = f => fs.readFileSync(f).toString('base64');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage();
  await p.setContent('<canvas id=c width=1200 height=750></canvas>');
  const T = AE + 'Rohdaten/Texturen/', tex = { DetA: 'SandDetail_Albedo', DetN: 'SandDetail_Normal', DetARM: 'SandDetail_ARM', Mac: 'SandMacro_Albedo', FeinA: 'ErdeFein_Albedo', FeinN: 'ErdeFein_Normal', WandA: 'Erdwand_Farbe', WandN: 'Erdwand_Normal' };
  for (const k in tex) tex[k] = [b64(T + tex[k] + '.jpg'), k.endsWith('A') || k == 'Mac'];
  await p.evaluate(async ([VS, FS, tex, m]) => {
    const g = window.g = document.getElementById('c').getContext('webgl2', { preserveDrawingBuffer: true, antialias: true });
    const sh = (t, s) => { const x = g.createShader(t); g.shaderSource(x, s); g.compileShader(x); const l = g.getShaderInfoLog(x); if (l) throw Error(l); return x; };
    const P = window.P = g.createProgram(); g.attachShader(P, sh(g.VERTEX_SHADER, VS)); g.attachShader(P, sh(g.FRAGMENT_SHADER, FS)); g.linkProgram(P); g.useProgram(P);
    const roh = s => Uint8Array.from(atob(s), x => x.charCodeAt(0));
    let i = 0;
    for (const k in tex) {
      const bm = await createImageBitmap(new Blob([roh(tex[k][0])]), { colorSpaceConversion: 'none' });
      g.activeTexture(g.TEXTURE0 + i); g.bindTexture(g.TEXTURE_2D, g.createTexture());
      g.texImage2D(g.TEXTURE_2D, 0, tex[k][1] ? g.SRGB8_ALPHA8 : g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, bm); g.generateMipmap(g.TEXTURE_2D);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR); g.uniform1i(g.getUniformLocation(P, k), i++);
    }
    [['p', 3], ['n', 3], ['w', 2]].forEach(([k, n]) => { const l = g.getAttribLocation(P, k); g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ARRAY_BUFFER, roh(m[k]), g.STATIC_DRAW); g.enableVertexAttribArray(l); g.vertexAttribPointer(l, n, g.FLOAT, false, 0, 0); });
    const ix = roh(m.i); g.bindBuffer(g.ELEMENT_ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ELEMENT_ARRAY_BUFFER, ix, g.STATIC_DRAW); window.zahl = ix.length / 4;
    g.enable(g.DEPTH_TEST);
  }, [VS, FS, tex, { p: b64(szene + '/sand_p.bin'), n: b64(szene + '/sand_n.bin'), w: b64(szene + '/sand_w.bin'), i: b64(szene + '/sand_i.bin') }]);
  for (const k of wahl.length ? wahl : Object.keys(SICHT)) {
    const [k0, z, h] = SICHT[k]; k0[2] += hoch; z[2] += hoch;
    const url = await p.evaluate(([e, z, h]) => {
      const sub = (a, b) => a.map((x, i) => x - b[i]), dot = (a, b) => a.reduce((s, x, i) => s + x * b[i], 0), len = a => Math.sqrt(dot(a, a)), nor = a => a.map(x => x / len(a));
      const cr = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
      const f = nor(sub(z, e)), r = nor(cr([0, 0, 1], f)), u = cr(f, r), D = len(sub(z, e)), s = 2 * D / h, n = D * .1, F = D * 6, A = (F + n) / (F - n), B = -2 * F * n / (F - n), as = 1200 / 750;
      const M = []; for (let j = 0; j < 3; j++) M.push(r[j] * s / as, u[j] * s, f[j] * A, f[j]); M.push(-dot(r, e) * s / as, -dot(u, e) * s, -dot(f, e) * A + B, -dot(f, e));
      g.uniformMatrix4fv(g.getUniformLocation(P, 'M'), false, M); g.uniform3fv(g.getUniformLocation(P, 'kam'), e);
      g.clearColor(.35, .36, .38, 1); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT); g.drawElements(g.TRIANGLES, zahl, g.UNSIGNED_INT, 0);
      return document.getElementById('c').toDataURL('image/jpeg', .92);
    }, [k0, z, h]);
    fs.writeFileSync(ziel + '_' + k + '.jpg', Buffer.from(url.split(',')[1], 'base64'));
  }
  await b.close();
})().catch(e => { console.log(String(e).slice(0, 2500)); process.exit(1); });
