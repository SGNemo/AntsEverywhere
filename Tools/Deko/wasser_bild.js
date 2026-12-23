// Bild der Flüssigkeiten mit dem echten Material-Code (WASSER_HLSL aus ae_deko.py), ohne Unreal: Scheibe im Browser gerechnet.
// Aufruf: node wasser_bild.js ZIEL     (Playwright mit Chromium nötig)
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const AE = path.join(__dirname, '../../Unreal/AntsEverywhere/'), py = fs.readFileSync(AE + 'Content/Python/ae_deko.py', 'utf8');
const c = py.match(/WASSER_HLSL = r"""([\s\S]*?)"""/)[1].replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(')
  .replace('mix(foto / 0.35, 1.0, ', 'mix(foto / 0.35, vec3(1.), ').replace(/frac\(/g, 'fract(').replace(/Texture2DSampleLevel\(Foto, FotoSampler/g, 'textureLod(Foto').replace(/pow\(abs\(bn\) \+ 1e-3, 8\.0\)/, 'pow(abs(bn) + 1e-3, vec3(8.))');
const FS = `#version 300 es
precision highp float; out vec4 o; uniform sampler2D Foto; uniform vec3 Schluck, Mittel; uniform float Radius, Tiefe, Welle, Schlamm, hoch;
float sat(float x){return clamp(x,0.,1.);}
vec3 F(vec3 P, vec3 Mitte, vec3 N, vec3 Blick, vec3 Kamera, inout vec3 NormalWS, inout float Rough){${c}}
vec3 raum(vec3 r){ return mix(vec3(.10,.08,.06), vec3(.30,.28,.26), sat(r.z)) + vec3(9.,8.,6.5) * smoothstep(.985, .995, dot(r, normalize(vec3(.5,.35,1.)))) + vec3(1.2,1.5,1.9) * step(abs(r.x / r.z + .9), .25) * step(abs(r.y / r.z), .35); }
void main(){ vec2 s = (gl_FragCoord.xy / 800. - .5) * 2.; vec3 k = vec3(0., -2.6, 3.4) * Radius * 1.25, f = normalize(-k), r = vec3(1.,0.,0.), u = cross(r, f);
 vec3 d = normalize(f + .20 * (s.x * r + s.y * u)), P = k - d * k.z / d.z; if (length(P.xy) > Radius) { o = vec4(.30,.28,.25,1.); return; }
 vec3 n; float ra; vec3 a = F(P, vec3(0.), vec3(0.,0.,1.), -d, k, n, ra); float fr = .02 + .98 * pow(1. - max(dot(n, -d), 0.), 5.);
 vec3 col = a * 3.2 * max(dot(n, normalize(vec3(.5,.35,1.))), 0.) + (ra < .3 ? raum(reflect(d, n)) * fr : vec3(0.)); o = vec4(pow(col / (1. + .35 * col), vec3(1. / 2.2)), 1.); }`;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage();
  await p.setContent('<canvas id=c width=800 height=800></canvas>');
  // Zahlen wie WASSER und STEIN in ae_deko.py
  for (const [name, foto, z] of [['wasser', 'T_Stein_grau', { Radius: .72, Tiefe: .32, Schluck: [.80, .50, .74], Mittel: [.27, .26, .24], Welle: .022, Schlamm: .8 }],
    ['zucker', 'T_Stein_hell', { Radius: .31, Tiefe: .20, Schluck: [.35, 1.5, 6], Mittel: [.36, .305, .23], Welle: .006, Schlamm: 0 }]]) {
    const url = await p.evaluate(async ([FS, jpg, z]) => {
      const c = document.getElementById('c'), g = c.getContext('webgl2', { preserveDrawingBuffer: true });
      const P = g.createProgram(), sh = (t, s) => { const x = g.createShader(t); g.shaderSource(x, s); g.compileShader(x); const l = g.getShaderInfoLog(x); if (l) throw Error(l); g.attachShader(P, x); };
      sh(g.VERTEX_SHADER, '#version 300 es\nvoid main(){ gl_Position = vec4(vec2[3](vec2(-1.,-1.), vec2(3.,-1.), vec2(-1.,3.))[gl_VertexID], 0., 1.); }'); sh(g.FRAGMENT_SHADER, FS); g.linkProgram(P); g.useProgram(P);
      const bm = await createImageBitmap(new Blob([Uint8Array.from(atob(jpg), x => x.charCodeAt(0))]), { colorSpaceConversion: 'none' });
      g.bindTexture(g.TEXTURE_2D, g.createTexture()); g.texImage2D(g.TEXTURE_2D, 0, g.SRGB8_ALPHA8, g.RGBA, g.UNSIGNED_BYTE, bm); g.generateMipmap(g.TEXTURE_2D);
      g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR);
      for (const k in z) { const l = g.getUniformLocation(P, k); Array.isArray(z[k]) ? g.uniform3fv(l, z[k]) : g.uniform1f(l, z[k]); }
      g.drawArrays(g.TRIANGLES, 0, 3); return c.toDataURL('image/jpeg', .93);
    }, [FS, fs.readFileSync(AE + 'Rohdaten/Deko/' + foto + '_farbe.jpg').toString('base64'), z]);
    fs.writeFileSync(process.argv[2] + '_' + name + '.jpg', Buffer.from(url.split(',')[1], 'base64'));
  }
  await b.close();
})().catch(e => { console.log(String(e).slice(0, 2500)); process.exit(1); });
