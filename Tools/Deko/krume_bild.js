// Bild der Erdkrumen mit dem echten Material-Code (STEIN_HLSL aus ae_deko.py), ohne Unreal. Eine Lampe, keine Schatten.
// Mit TEPPICH=1 liegen sie auf dem Krümelboden (SM_Teppich_*, KORN_HLSL).
// Aufruf: node krume_bild.js ZIEL.jpg [Bildbreite in cm]     LAMPE="-3,-2,1.5" = flaches Licht     (Playwright mit Chromium nötig)
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const [ziel, breite = '1'] = process.argv.slice(2), AE = path.join(__dirname, '../../Unreal/AntsEverywhere/');
const py = fs.readFileSync(AE + 'Content/Python/ae_deko.py', 'utf8'), teil = n => py.match(new RegExp('^' + n + ' = r"""([\\s\\S]*?)"""', 'm'))[1];
const [, foto, kachel, ...z] = py.match(/"krume": \("(\w+)", ([\d.]+), \(([^)]*)\), \(([^)]*)\), \(([^)]*)\), ([\d.]+)\)/), [dunkel, mittel, hell, rau] = z;
const c = teil('STEIN_HLSL').replace('//PIXEL', teil('PIXEL_HLSL')).replace('//KOERNCHEN', teil('KOERNCHEN_HLSL'))
  .replace(/#(define|undef) BT.*/g, '').replace(/BTS\((\w+), ([^)]*)\)/g, 'textureLod($1, $2, lodQ)').replace(/BTF\((\w+), ([^)]*)\)/g, 'textureLod($1, $2, lodF)')
  .replace(/BRANCH /g, '').replace(/frac\(/g, 'fract(').replace(/float3\(ke & 1, \(ke >> 1\) & 1, \(ke >> 2\) & 1\)/, 'float3(float(ke & 1), float((ke >> 1) & 1), float((ke >> 2) & 1))')
  .replace('float3(kx, ky, kz)', 'float3(float(kx), float(ky), float(kz))').replace('lerp(1.0 - ku, ku, kc)', 'lerp(float3(1.0) - ku, ku, kc)').replace('lerp(1.0, fine', 'lerp(float3(1.0), fine').replace('pow(abs(n), 5.0)', 'pow(abs(n), float3(5.0))')
  .replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(');
const kq = teil('KORN_HLSL').replace('//PIXEL', teil('PIXEL_HLSL')), k0 = kq.indexOf('struct FKornRauschen'), k1 = kq.indexOf('} k;');
const gl = s => s.replace(/frac\(/g, 'fract(').replace(/k\.R\(/g, 'kR(').replace(/const (\w+) (\w+)\[6\] = \{([^}]*)\}(?:, (\w+)\[6\] = \{([^}]*)\})?;/g, (_, t, a, w, b, x) => `const ${t} ${a}[6] = ${t}[6](${w});` + (b ? `const ${t} ${b}[6] = ${t}[6](${x});` : ''))
  .replace('(int)(UV.x * 5.0 + 0.5)', 'int(UV.x * 5.0 + 0.5)').replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(');
const kf = gl(kq.slice(kq.indexOf('{', k0) + 1, k1).replace('float4 R(', 'float4 kR(')), kc = gl(kq.slice(0, k0) + kq.slice(k1 + 4));
const FK = `#version 300 es
precision highp float;
#define RAYHITGROUPSHADER 0
in vec3 vP; in vec3 vN; in vec2 vU; in vec3 vC; flat in float vZ; out vec4 o; uniform vec3 kam;
float sat(float x){return clamp(x,0.,1.);}
${kf}
vec3 F(vec3 P, vec3 N, vec2 UV, float Zufall, float Tiefe, vec3 Licht, inout vec3 NormalWS, inout float Rough, inout float AO){${kc}}
void main(){ vec3 n; float r, ao; vec3 a = F(vP, normalize(vN), vU, vZ, length(kam - vP), vC, n, r, ao); LICHT }`;
const FS = `#version 300 es
precision highp float;
#define RAYHITGROUPSHADER 0
in vec3 vP; in vec3 vN; flat in float vZ; out vec4 o; uniform vec3 kam; uniform sampler2D Foto, Relief, Maske;
float sat(float x){return clamp(x,0.,1.);}
vec3 F(vec3 P, vec3 N, float Zufall, vec3 Sauber, float Kachel, float Fein, float Texel, float RauMin, float Tiefe, vec3 Dunkel, vec3 Mittel, vec3 Hell, inout vec3 NormalWS, inout float Rough, inout float AO){${c}}
void main(){ vec3 n; float r, ao; vec3 a = F(vP, normalize(vN), vZ, vec3(1.), ${kachel}, 9., 1024., ${rau}, length(kam - vP), vec3(${dunkel}), vec3(${mittel}), vec3(${hell}), n, r, ao);
 LICHT }`;
const LICHT = ` vec3 V = normalize(kam - vP), L = normalize(vec3(${process.env.LAMPE || '-1.5,-1.,3.'})), H = normalize(V + L); float nl = max(dot(n, L), 0.) * smoothstep(-.1, .2, dot(normalize(vN), L)), nh = max(dot(n, H), 0.), al = r * r;
 float D = al * al / max(3.14159 * pow(nh * nh * (al * al - 1.) + 1., 2.), 1e-5);
 vec3 col = a * (nl * vec3(3.6, 3.2, 2.7) + ao * mix(vec3(.45, .40, .36), vec3(.75, .78, .85), .5 + .5 * n.z)) + .02 * D * nl * .5;
 col = col * (2.51 * col + .03) / (col * (2.43 * col + .59) + .14); o = vec4(pow(col, vec3(1. / 2.2)), 1.); `;
const VS = `#version 300 es
in vec3 p; in vec3 n; in vec2 t; in vec3 c; out vec2 vU; out vec3 vC; uniform mat4 M; uniform vec4 ort; uniform float dreh, zufall; out vec3 vP; out vec3 vN; flat out float vZ;
vec3 d(vec3 v){ return vec3(cos(dreh) * v.x - sin(dreh) * v.y, sin(dreh) * v.x + cos(dreh) * v.y, v.z); }
void main(){ vP = d(p.xzy * 100.) * ort.w + ort.xyz; vN = d(n.xzy); vZ = zufall; vU = t; vC = c; gl_Position = M * vec4(vP, 1.); }`;
function glb(f) {
  const d = fs.readFileSync(f), n = d.readUInt32LE(12), j = JSON.parse(d.slice(20, 20 + n)), a = j.meshes[0].primitives[0];
  const teil = i => { const v = j.bufferViews[j.accessors[i].bufferView]; return d.slice(28 + n + (v.byteOffset || 0), 28 + n + (v.byteOffset || 0) + v.byteLength).toString('base64'); };
  return { p: teil(a.attributes.POSITION), n: teil(a.attributes.NORMAL), t: teil(a.attributes.TEXCOORD_0), c: teil(a.attributes.COLOR_0), i: teil(a.indices), lang: j.accessors[a.indices].componentType == 5125 };
}
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage(), T = AE + 'Rohdaten/Deko/';
  await p.setContent('<canvas id=c width=1600 height=900></canvas>');
  const b64 = f => fs.readFileSync(f).toString('base64');
  const url = await p.evaluate(async ([VS, FS, FK, tex, formen, teppich, B]) => {
    const g = document.getElementById('c').getContext('webgl2', { preserveDrawingBuffer: true, antialias: true });
    const sh = (t, s) => { const x = g.createShader(t); g.shaderSource(x, s); g.compileShader(x); const l = g.getShaderInfoLog(x); if (l) throw Error(l); return x; };
    const prog = f => { const p = g.createProgram(); g.attachShader(p, sh(g.VERTEX_SHADER, VS)); g.attachShader(p, sh(g.FRAGMENT_SHADER, f)); ['p', 'n', 't', 'c'].forEach((k, i) => g.bindAttribLocation(p, i, k)); g.linkProgram(p); return p; };
    const PS = prog(FS), PK = prog(FK); let P = PS; g.useProgram(P);
    const roh = s => Uint8Array.from(atob(s), x => x.charCodeAt(0)), U = k => g.getUniformLocation(P, k);
    let i = 0;
    for (const k of ['Foto', 'Relief', 'Maske']) {
      const bm = await createImageBitmap(new Blob([roh(tex[k])]), { colorSpaceConversion: 'none' });
      g.activeTexture(g.TEXTURE0 + i); g.bindTexture(g.TEXTURE_2D, g.createTexture()); g.texImage2D(g.TEXTURE_2D, 0, k == 'Foto' ? g.SRGB8_ALPHA8 : g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, bm); g.generateMipmap(g.TEXTURE_2D);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR); g.uniform1i(U(k), i++);
    }
    const D = B / .728, e = [-D * .72, 0, D * .69], sub = (a, b) => a.map((x, i) => x - b[i]), dot = (a, b) => a.reduce((s, x, i) => s + x * b[i], 0), nor = a => a.map(x => x / Math.sqrt(dot(a, a)));
    const cr = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    const f = nor(sub([0, 0, 0], e)), r = nor(cr([0, 0, 1], f)), u = cr(f, r), s = 2 / .728, n = D * .1, F = D * 6, A = (F + n) / (F - n), C = -2 * F * n / (F - n), M = [];
    for (let j = 0; j < 3; j++) M.push(r[j] * s, u[j] * s * 16 / 9, f[j] * A, f[j]); M.push(-dot(r, e) * s, -dot(u, e) * s * 16 / 9, -dot(f, e) * A + C, -dot(f, e));
    g.uniformMatrix4fv(U('M'), false, M); g.uniform3fv(U('kam'), e); g.clearColor(.12, .10, .08, 1); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT); g.enable(g.DEPTH_TEST);
    const lade = m => {
      [[m.p, 3, g.FLOAT], [m.n, 3, g.FLOAT], [m.t, 2, g.FLOAT], [m.c, 4, g.UNSIGNED_SHORT]].forEach(([x, n, a], l) => { g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ARRAY_BUFFER, roh(x), g.STATIC_DRAW); g.enableVertexAttribArray(l); g.vertexAttribPointer(l, n, a, a != g.FLOAT, 0, 0); });
      const ix = roh(m.i); g.bindBuffer(g.ELEMENT_ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ELEMENT_ARRAY_BUFFER, ix, g.STATIC_DRAW); return ix;
    };
    if (teppich.length) {
      P = PK; g.useProgram(P); g.uniformMatrix4fv(U('M'), false, M); g.uniform3fv(U('kam'), e);
      teppich.forEach((m, f) => { const ix = lade(m); for (let y = -4; y <= 4; y++) for (let x = -3; x <= 5; x++) { const q = (x + 3) * 9 + y + 4; if (q % 3 != f) continue;
        g.uniform4f(U('ort'), x * .46 + .1 * Math.sin(q * 7), y * .46 + .1 * Math.sin(q * 3), -.02, .85 + .3 * (q * .37 % 1)); g.uniform1f(U('dreh'), q * 2.4); g.uniform1f(U('zufall'), q * .618 % 1); g.drawElements(g.TRIANGLES, ix.length / (m.lang ? 4 : 2), m.lang ? g.UNSIGNED_INT : g.UNSIGNED_SHORT, 0); } });
      P = PS; g.useProgram(P);
    }
    const G = [.17, .11, .22, .07, .13, .09, .055, .19]; let k = 0;
    for (const m of formen) {
      const ix = lade(m);
      for (let a = 0; a < 4; a++, k++) {
        g.uniform4f(U('ort'), (k % 2 - .5) * .28, ((k >> 1) - 1.5) * .24, 0, G[k]); g.uniform1f(U('dreh'), k * 2.1); g.uniform1f(U('zufall'), (k * .37 + .1) % 1);
        g.drawElements(g.TRIANGLES, ix.length / (m.lang ? 4 : 2), m.lang ? g.UNSIGNED_INT : g.UNSIGNED_SHORT, 0);
      }
    }
    return document.getElementById('c').toDataURL('image/jpeg', .93);
  }, [VS, FS.replace('LICHT', LICHT), FK.replace('LICHT', LICHT), { Foto: b64(T + foto + '_farbe.jpg'), Relief: b64(T + foto + '_normal.jpg'), Maske: b64(T + foto + '_maske.jpg') }, [glb(T + 'SM_Krume_A.glb'), glb(T + 'SM_Krume_B.glb')], process.env.TEPPICH ? ['A', 'B', 'C'].map(k => glb(T + 'SM_Teppich_' + k + '.glb')) : [], +breite]);
  fs.writeFileSync(ziel, Buffer.from(url.split(',')[1], 'base64'));
  await b.close();
})().catch(e => { console.log(String(e).slice(0, 2500)); process.exit(1); });
