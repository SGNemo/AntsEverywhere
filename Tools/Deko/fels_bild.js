// Bild eines Felsens mit dem echten Material-Code (FELS_HLSL aus ae_deko.py), ohne Unreal. Eine Lampe, keine Schatten.
// Aufruf: node fels_bild.js ZIEL.jpg [Form, z. B. A] [Bildbreite in cm] [Höhe des Blickpunkts in cm]     (Playwright mit Chromium nötig)
// Vergleich zweier Fassungen: AE_DEKO=alte/ae_deko.py nimmt das Material aus einer anderen Datei, Form Bachfels =
// Felsstufe am Bach, ZIEL.png speichert verlustfrei. Ausgegeben wird die Rechenzeit je Bild (Software-Grafik, nur zum Vergleichen untereinander).
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const [ziel, form = 'A', breite = '3', hoch = '2'] = process.argv.slice(2), AE = path.join(__dirname, '../../Unreal/AntsEverywhere/'), D = AE + 'Rohdaten/Deko/';
const py = fs.readFileSync(process.env.AE_DEKO || AE + 'Content/Python/ae_deko.py', 'utf8'), teil = n => py.match(new RegExp('^' + n + ' = r"""([\\s\\S]*?)"""', 'm'))[1];
const netz = form == 'Bachfels' ? 'SM_Bachfels' : 'SM_Fels_' + form;
const satz = { ...JSON.parse(fs.readFileSync(D + 'deko.json')), ...JSON.parse(fs.readFileSync(D + 'bach.json')) }[netz].textur, ton = py.match(new RegExp('"' + satz + '": \\(([^)]*)\\)'))[1];
const q = teil('FELS_HLSL').replace('//PIXEL', teil('PIXEL_HLSL')), a = q.indexOf('struct FFels'), e = q.indexOf('} f;');
const gl = s => s.replace(/#(define|undef) FT.*/g, '').replace(/FTQ\((\w+), ([^)]*)\)/g, 'textureLod($1, $2, lodQ)').replace(/FTZ\((\w+), ([^)]*)\)/g, 'textureLod($1, $2, lodZ)')
  .replace(/Texture2DSampleLevel\(Foto, FotoSampler, /g, 'textureLod(Foto, ').replace(/frac\(/g, 'fract(').replace(/\bf\.([HNWG])\(/g, 'f$1(')
  .replace('float3(lx, ly, lz)', 'float3(float(lx), float(ly), float(lz))').replace('pow(abs(normalize(N)), 5.0)', 'pow(abs(normalize(N)), float3(5.0))').replace(/dot\(foto, (.*?\))\)\.xxx/g, 'float3(dot(foto, $1))')
  .replace(/dot\(([^;]*), 1\.0 \/ 3\.0\) \/ 0\.35/g, 'dot($1, float3(1.0 / 3.0)) / 0.35').replace(/BRANCH /g, '').replace('float4 rauh = 0.0; float rs', 'float4 rauh = float4(0.0); float rs').replace('float4(ra.xxx, ra)', 'ra').replace(', 1.08, tief)', ', float3(1.08), tief)')
  .replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(');
const kf = gl(q.slice(q.indexOf('{', a) + 1, e)).replace(/float H\(/, 'float fH(').replace(/float N\(/, 'float fN(').replace(/float W\(/, 'float fW(').replace(/float4? G\(|vec4 G\(/, 'vec4 fG(').replace(/([^\w.f])H\(/g, '$1fH(').replace(/([^\w.f])N\(p/g, '$1fN(p');
const c = gl(q.slice(0, a) + q.slice(e + 4));
const FS = `#version 300 es
precision highp float;
#define RAYHITGROUPSHADER 0
in vec3 vP; in vec3 vN; in vec2 vU; in vec3 vC; out vec4 o; uniform vec3 kam; uniform sampler2D Foto, NorT, Stein, Relief;
float sat(float x){return clamp(x,0.,1.);} vec3 sat(vec3 x){return clamp(x,0.,1.);}
${kf}
vec3 F(vec3 P, vec3 N, vec3 Scharf, vec3 Ton, vec3 Ecke, vec3 Nah, float Tiefe, vec2 UV, inout vec3 NormalWS, inout float Rough, inout float AO){${c}}
void main(){ vec3 n, N = normalize(vN); float r, ao;
 vec3 q1 = dFdx(vP), q2 = dFdy(vP); vec2 s1 = dFdx(vU), s2 = dFdy(vU); float dt = s1.x * s2.y - s2.x * s1.y;
 vec3 T = normalize((q1 * s2.y - q2 * s1.y) * sign(dt) + 1e-9), B = normalize((q2 * s1.x - q1 * s2.x) * sign(dt) + 1e-9), t = texture(NorT, vU).xyz * 2. - 1.;
 vec3 a = F(vP, N, texture(Foto, vU).rgb, vec3(${ton}), vC, normalize(T * t.x - B * t.y + N * t.z), length(kam - vP), vU, n, r, ao);
 vec3 V = normalize(kam - vP), L = normalize(vec3(-6., -5., 11.) - vP), H = normalize(V + L); float al = r * r, nh = max(dot(n, H), 0.), nl = max(dot(n, L), 0.);
 float D = al * al / max(3.14159 * pow(nh * nh * (al * al - 1.) + 1., 2.), 1e-5);
 vec3 col = a * (nl * vec3(3.4, 3.0, 2.5) + ao * mix(vec3(.35, .32, .28), vec3(.75, .78, .85), .5 + .5 * n.z)) + .02 * D * nl * .25 * vec3(3.1, 2.8, 2.4);
 col = col * (2.51 * col + .03) / (col * (2.43 * col + .59) + .14); o = vec4(pow(col, vec3(1. / 2.2)), 1.); }`;
const VS = `#version 300 es
in vec3 p; in vec3 n; in vec2 u; in vec4 c; uniform mat4 M; out vec3 vP; out vec3 vN; out vec2 vU; out vec3 vC;
void main(){ vP = vec3(p.x, p.z, p.y) * 100.; vN = vec3(n.x, n.z, n.y); vU = u; vC = c.rgb; gl_Position = M * vec4(vP, 1.); }`;
const buf = fs.readFileSync(D + netz + '.glb'), jl = buf.readUInt32LE(12), j = JSON.parse(buf.slice(20, 20 + jl)), bin = buf.slice(28 + jl), pr = j.meshes[0].primitives[0];
const feld = i => { const A = j.accessors[i], v = j.bufferViews[A.bufferView], o = (v.byteOffset || 0) + (A.byteOffset || 0); return { d: bin.slice(o, o + v.byteLength).toString('base64'), t: A.componentType, n: { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 }[A.type], z: A.count, norm: !!A.normalized || A.componentType != 5126 }; };
const m = { p: feld(pr.attributes.POSITION), n: feld(pr.attributes.NORMAL), u: feld(pr.attributes.TEXCOORD_0), c: feld(pr.attributes.COLOR_0), i: feld(pr.indices) };
const b64 = f => fs.readFileSync(f).toString('base64');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage();
  await p.setContent('<canvas id=c width=1500 height=950></canvas>');
  const tex = { Foto: [b64(D + 'T_Deko_' + satz + '_farbe.jpg'), 1], NorT: [b64(D + 'T_Deko_' + satz + '_normal.jpg'), 0], Stein: [b64(D + 'T_Stein_fels_farbe.jpg'), 1], Relief: [b64(D + 'T_Stein_fels_normal.jpg'), 0] };
  const url = await p.evaluate(async ([VS, FS, tex, m, B, Z, png]) => {
    const g = document.getElementById('c').getContext('webgl2', { preserveDrawingBuffer: true, antialias: true });
    const sh = (t, s) => { const x = g.createShader(t); g.shaderSource(x, s); g.compileShader(x); const l = g.getShaderInfoLog(x); if (l) throw Error(l); return x; };
    const P = g.createProgram(); g.attachShader(P, sh(g.VERTEX_SHADER, VS)); g.attachShader(P, sh(g.FRAGMENT_SHADER, FS)); g.linkProgram(P); g.useProgram(P);
    const roh = s => Uint8Array.from(atob(s), x => x.charCodeAt(0));
    let i = 0;
    for (const k in tex) {
      const bm = await createImageBitmap(new Blob([roh(tex[k][0])]), { colorSpaceConversion: 'none' });
      g.activeTexture(g.TEXTURE0 + i); g.bindTexture(g.TEXTURE_2D, g.createTexture());
      g.texImage2D(g.TEXTURE_2D, 0, tex[k][1] ? g.SRGB8_ALPHA8 : g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, bm); g.generateMipmap(g.TEXTURE_2D);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR); g.uniform1i(g.getUniformLocation(P, k), i++);
    }
    for (const k of 'pnuc') { const l = g.getAttribLocation(P, k); g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ARRAY_BUFFER, roh(m[k].d), g.STATIC_DRAW); g.enableVertexAttribArray(l); g.vertexAttribPointer(l, m[k].n, m[k].t, m[k].norm, 0, 0); }
    g.bindBuffer(g.ELEMENT_ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ELEMENT_ARRAY_BUFFER, roh(m.i.d), g.STATIC_DRAW);
    g.enable(g.DEPTH_TEST);
    const sub = (a, b) => a.map((x, i) => x - b[i]), dot = (a, b) => a.reduce((s, x, i) => s + x * b[i], 0), nor = a => a.map(x => x / Math.sqrt(dot(a, a))), cr = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    const D = B * 1.55 + 3, z = [0, 0, Z], e = [-D * .85, D * .25, Z + D * .45], f = nor(sub(z, e)), r = nor(cr([0, 0, 1], f)), u = cr(f, r), L = Math.sqrt(dot(sub(z, e), sub(z, e))), as = 1500 / 950, s = 2 * (L - 1.5) * as / B, n = .1, F = L * 4, A = (F + n) / (F - n), Q = -2 * F * n / (F - n);
    const M = []; for (let j = 0; j < 3; j++) M.push(r[j] * s / as, u[j] * s, f[j] * A, f[j]); M.push(-dot(r, e) * s / as, -dot(u, e) * s, -dot(f, e) * A + Q, -dot(f, e));
    g.uniformMatrix4fv(g.getUniformLocation(P, 'M'), false, M); g.uniform3fv(g.getUniformLocation(P, 'kam'), e);
    g.clearColor(.35, .36, .38, 1); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT); g.drawElements(g.TRIANGLES, m.i.z, m.i.t, 0);
    // Rechenzeit: fertiges Tiefenbild, also genau ein Fels-Bildpunkt je Bildpunkt; Zeit für die Ecken (Ausschnitt 1 x 1) abziehen
    const bild = document.getElementById('c').toDataURL(png ? 'image/png' : 'image/jpeg', .93), eins = new Uint8Array(4), zeit = [];
    g.depthFunc(g.LEQUAL); g.enable(g.SCISSOR_TEST);
    for (const a of [[0, 0, 1, 1], [0, 0, 1500, 950]]) {
      let best = 1e9; g.scissor(...a);
      for (let k = 0; k < 6; k++) { const t = performance.now(); g.drawElements(g.TRIANGLES, m.i.z, m.i.t, 0); g.readPixels(750, 475, 1, 1, g.RGBA, g.UNSIGNED_BYTE, eins); best = Math.min(best, performance.now() - t); }
      zeit.push(best);
    }
    return [bild, zeit[1] - zeit[0]];
  }, [VS, FS, tex, m, +breite, +hoch, ziel.endsWith('.png')]);
  fs.writeFileSync(ziel, Buffer.from(url[0].split(',')[1], 'base64'));
  console.log('Rechenzeit je Bild: ' + url[1].toFixed(0) + ' ms');
  await b.close();
})().catch(e => { console.log(String(e).slice(0, 2500)); process.exit(1); });
