// Bach und Wasserfall mit dem echten Material-Code (BACH_HLSL, FALL_HLSL aus ae_deko.py), ohne Unreal, im Browser gerechnet.
// Vorher build/dekoszene out/spiel und python3 wald_bild.py. Aufruf: node bach_wasser.js ZIEL [Zeit in s]     (Playwright mit Chromium nötig)
const { chromium } = require('playwright'), fs = require('fs'), path = require('path');
const AE = path.join(__dirname, '../../Unreal/AntsEverywhere/'), py = fs.readFileSync(AE + 'Content/Python/ae_deko.py', 'utf8');
const glsl = n => py.match(new RegExp(n + ' = r"""([\\s\\S]*?)"""'))[1].replace(/float([234])/g, 'vec$1').replace(/\blerp\(/g, 'mix(').replace(/saturate\(/g, 'sat(').replace(/frac\(/g, 'fract(')
  .replace(/Texture2DSampleLevel\(Foto, FotoSampler/g, 'textureLod(Foto').replace(/vec2 g = 0\.0;/g, 'vec2 g = vec2(0.);').replace(/0\.5 \* ph/g, '.5 * float(ph)').replace(/3\.7 \* ph/g, '3.7 * float(ph)').replace(/\b(\d+\.\d+) \* k\b/g, '$1 * float(k)').replace(/\+ k\)/g, '+ float(k))').replace(/vec2\(jj % 3 - 1, jj \/ 3 - 1\)/g, 'vec2(float(jj % 3 - 1), float(jj / 3 - 1))')  .replace(/fmod\(/g, 'mod(').replace(/dd([xy])\(/g, (m, a) => 'dFd' + a + '(').replace(/atan2\(/g, 'atan(').replace(/float\(\(vec/g, 'float((vec');
const s = JSON.parse(fs.readFileSync(path.join(__dirname, 'out/spiel/szene.json'), 'utf8'));
// Hilfsfunktionen stehen in HLSL in einer struct, in GLSL davor
const [, fallR0, fallH0] = glsl('FALL_HLSL').match(/struct \w+\s*\{([\s\S]*?)\n\} w;([\s\S]*)/), fallR = fallR0, fallH = fallH0.replace(/w\.R\(/g, 'R(').replace(/w\.H\(/g, 'H(').replace(/w\.W\(/g, 'W(').replace(/w\.Blasen\(/g, 'Blasen(');
const wpo = glsl('FALL_WPO').replace('floor(Farbe', 'floor(Farbe');
const FS = `#version 300 es
precision highp float; precision highp int; out vec4 o; in vec3 P; in vec3 N; in vec2 A; in vec3 B; uniform sampler2D Foto, Bild; uniform mat4 M; uniform vec2 Schirm; uniform vec3 Kamera, Fall; uniform float Zeit; uniform int Was;
float sat(float x){return clamp(x,0.,1.);} vec3 sat(vec3 x){return clamp(x,0.,1.);} const vec3 Schluck = vec3(1.40, 1.31, 1.85);
vec3 Bach(vec3 Blick, vec2 Tief, vec2 Fluss, inout vec3 NormalWS, inout float Rough, inout float Glanz){${glsl('BACH_HLSL')}}
${fallR}
vec3 Strahl(vec3 Blick, vec2 Uv, inout vec3 NormalWS, inout float Deckung, inout vec3 Versatz, inout vec3 Durch, inout float Rau, inout float Glanz){ vec3 Farbe = B; ${fallH}}
// Umgebung wie im Wald: helle Himmelslücken zwischen dunklem Laub, warmer Boden, Sonne
float rh(vec3 p){ p = fract(p * .3183 + vec3(.71, .113, .419)); p *= 17.; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float rn(vec3 p){ vec3 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f); return mix(mix(mix(rh(i), rh(i + vec3(1,0,0)), f.x), mix(rh(i + vec3(0,1,0)), rh(i + vec3(1,1,0)), f.x), f.y), mix(mix(rh(i + vec3(0,0,1)), rh(i + vec3(1,0,1)), f.x), mix(rh(i + vec3(0,1,1)), rh(i + vec3(1,1,1)), f.x), f.y), f.z); }
uniform sampler2D Wald; vec3 raum(vec3 r, float ra){ vec3 q = textureLod(Wald, vec2(.5 + atan(r.y, r.x) / 6.28318, acos(clamp(r.z, -1., 1.)) / 3.14159), 1.5 + 34. * ra * ra).rgb; return q * q * 9. + (ra > .2 ? 0. : 1.) * vec3(40.,36.,30.) * smoothstep(.994, .998, dot(r, normalize(vec3(-.5,.35,1.)))); }
void main(){ vec3 V = normalize(Kamera - P), n = normalize(N), a; float glz = .25, ra = .6, deck = 1.; vec3 dahinter = vec3(0.);
 if (Was == 0) a = Bach(V, A, B.xy, n, ra, glz); else if (Was == 1) { vec3 vs, du; a = Strahl(V, A, n, deck, vs, du, ra, glz); ra *= .55; vec4 q0 = M * vec4(P, 1.), q1 = M * vec4(P + vs, 1.); dahinter = pow(texture(Bild, clamp(gl_FragCoord.xy / Schirm + .5 * (q1.xy / q1.w - q0.xy / q0.w), .002, .998)).rgb, vec3(2.2)); dahinter = dahinter / max(1. - .35 * dahinter, .05) * du; } else { a = Was == 2 ? vec3(.10,.07,.045) * (1. - .55 * sat(A.x)) : mix(vec3(.07,.044,.027), textureLod(Foto, P.xy / 3.4 + P.z * .3, 2.).rgb * .35 * (.45 + .55 * B.y), B.x); if (Was == 3) { float na = smoothstep(.15, .85, 1. - B.z); a *= mix(vec3(1.), vec3(.30,.31,.28), na); ra = mix(.6, .34, na); } }
 vec3 l = normalize(vec3(-.5,.35,1.)); float fr = (.02 + .98 * pow(1. - max(dot(n, V), 0.), 5.)) * min(1., glz * 4.);
 vec3 col = a * (2.6 * max(dot(n, l), 0.) + .5) + raum(reflect(-V, n), ra) * fr * smoothstep(.45, .1, ra) + dahinter; o = vec4(pow(col / (1. + .35 * col), vec3(1. / 2.2)), deck); }`;
const VS = `#version 300 es
in vec3 p; in vec3 q; in vec2 a; in vec3 b; out vec3 P; out vec3 N; out vec2 A; out vec3 B; uniform mat4 M; uniform float Zeit; uniform int Was; vec3 Spring(vec2 Uv, vec3 Farbe, vec3 N){${wpo}} void main(){ vec3 s = Was == 1 ? Spring(a, b, q) : vec3(0.); P = p + s; N = q; A = a; B = b; gl_Position = M * vec4(P, 1.); }`;
const L = n => fs.readFileSync(path.join(__dirname, 'out/spiel', n)).toString('base64');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=swiftshader', '--enable-unsafe-swiftshader'] }), p = await b.newPage();
  p.on('console', m => console.log(m.text()));
  await p.setContent('<canvas id=c width=3300 height=2250></canvas>');
  const glb = n => fs.readFileSync(AE + 'Rohdaten/Deko/' + n + '.glb').toString('base64');
  const [fx, fy, fz, ax, ay, az] = s.bach;
  for (const [name, von, nach, br] of [['bach', [-6.4, 5.0, fy + 4.6], [-.2, 6.6, fy], .42], ['fall', [-.6, 5.6, fy + 2.0], [3.6, 7.5, fy + 1.0], .55], ['nah', [-1.6, 4.9, fy + 1.5], [-.2, 6.4, fy], .5], ['flach', [-3.5, 6.3, fy + 1.1], [3.5, 6.6, fy + .7], .32], ['seite', [3.0, 11.2, fy + 2.4], [4.1, 7.6, fy + 1.1], .42], ['film', [-.6, 6.9, fy + 2.6], [4.0, 7.45, fy + 1.35], .40]]) {
    const url = await p.evaluate(async ([FS, VS, d, von, nach, br, null_, fall, zeit]) => {
      const c = document.getElementById('c'), g = c.getContext('webgl2', { preserveDrawingBuffer: true, antialias: true });
      const u8 = x => Uint8Array.from(atob(x), y => y.charCodeAt(0)), P = g.createProgram(), sh = (t, s) => { const x = g.createShader(t); g.shaderSource(x, s); g.compileShader(x); const l = g.getShaderInfoLog(x); if (l) throw Error(l); g.attachShader(P, x); };
      sh(g.VERTEX_SHADER, VS); sh(g.FRAGMENT_SHADER, FS); g.linkProgram(P); g.useProgram(P);
      const bm = await createImageBitmap(new Blob([u8(d.foto)]), { colorSpaceConversion: 'none' });
      const wm = await createImageBitmap(new Blob([u8(d.wald)]), { colorSpaceConversion: 'none' }); g.activeTexture(g.TEXTURE2); g.bindTexture(g.TEXTURE_2D, g.createTexture()); g.texImage2D(g.TEXTURE_2D, 0, g.RGBA8, g.RGBA, g.UNSIGNED_BYTE, wm); g.generateMipmap(g.TEXTURE_2D); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR); g.uniform1i(g.getUniformLocation(P, 'Wald'), 2); g.activeTexture(g.TEXTURE0); g.bindTexture(g.TEXTURE_2D, g.createTexture()); g.texImage2D(g.TEXTURE_2D, 0, g.SRGB8_ALPHA8, g.RGBA, g.UNSIGNED_BYTE, bm); g.generateMipmap(g.TEXTURE_2D); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR_MIPMAP_LINEAR);
      const f = x => new Float32Array(u8(x).buffer), it = x => new Uint32Array(u8(x).buffer), dreh = v => { const r = new Float32Array(v.length); for (let i = 0; i < v.length; i += 3) { r[i] = v[i + 2]; r[i + 1] = v[i]; r[i + 2] = v[i + 1]; } return r; }, zwei = v => { const r = new Float32Array(v.length); for (let i = 0; i < v.length; i += 2) { r[i] = v[i + 1]; r[i + 1] = v[i]; } return r; };
      const teil = x => { const a = u8(x).buffer, dv = new DataView(a), n = dv.getUint32(12, true), j = JSON.parse(new TextDecoder().decode(new Uint8Array(a, 20, n))), b0 = 28 + n, q = j.meshes[0].primitives[0], rd = i => { const k = j.accessors[i], v = j.bufferViews[k.bufferView], z = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4 }[k.type]; return [k, new Uint8Array(a.slice(b0 + (v.byteOffset || 0) + (k.byteOffset || 0), b0 + (v.byteOffset || 0) + (k.byteOffset || 0) + k.count * z * (k.componentType === 5126 || k.componentType === 5125 ? 4 : 2))).buffer]; };
        const [ , po] = rd(q.attributes.POSITION), [ , no] = rd(q.attributes.NORMAL), uv = q.attributes.TEXCOORD_0 !== undefined ? new Float32Array(rd(q.attributes.TEXCOORD_0)[1]) : null, [ik, ix] = rd(q.indices);
        const p = new Float32Array(po), nn = new Float32Array(no), r = new Float32Array(p.length), m = new Float32Array(p.length);
        // glTF (x, y oben, z) -> Unreal-Achsen; die Dateien liegen mit x hinten, y rechts in Blender
        const s = p.reduce((m, x) => Math.max(m, Math.abs(x)), 0) < .2 ? 100 : 1; for (let i = 0; i < p.length; i += 3) { r[i] = p[i] * s + null_[0]; r[i + 1] = p[i + 2] * s + null_[1]; r[i + 2] = p[i + 1] * s + null_[2]; m[i] = nn[i]; m[i + 1] = nn[i + 2]; m[i + 2] = nn[i + 1]; }
        const fk = q.attributes.COLOR_0 !== undefined ? rd(q.attributes.COLOR_0) : null; let rot = null;
        if (fk) { const w = fk[0].componentType === 5126 ? new Float32Array(fk[1]) : new Uint16Array(fk[1]), t = fk[0].componentType === 5126 ? 1 : 65535; rot = new Float32Array(p.length); for (let i = 0; i < p.length / 3; i++) { rot[3 * i] = w[4 * i] / t; rot[3 * i + 1] = w[4 * i + (d.felsrot ? 2 : 1)] / t; rot[3 * i + 2] = w[4 * i + 2] / t; } }
        return [r, m, uv, ik.componentType === 5125 ? new Uint32Array(ix) : Uint32Array.from(new Uint16Array(ix)), rot]; };
      const sub = (a, b) => a.map((x, i) => x - b[i]), dot = (a, b) => a.reduce((s, x, i) => s + x * b[i], 0), nor = a => a.map(x => x / Math.hypot(...a)), kr = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
      const fw = nor(sub(nach, von)), re = nor(kr([0, 0, 1], fw)), up = kr(fw, re), k = 1 / br, asp = c.width / c.height, near = .2, far = 60, A = (far + near) / (far - near), B = -2 * far * near / (far - near);
      const M = []; for (let i = 0; i < 3; i++) M.push(re[i] * k / asp, up[i] * k, fw[i] * A, fw[i]); M.push(-dot(re, von) * k / asp, -dot(up, von) * k, -dot(fw, von) * A + B, -dot(fw, von));
      const U = n => g.getUniformLocation(P, n); g.uniformMatrix4fv(U('M'), false, M); g.uniform3fv(U('Kamera'), von); g.uniform3fv(U('Fall'), fall); g.uniform1f(U('Zeit'), zeit); g.uniform1i(U('Foto'), 0); g.uniform1i(U('Bild'), 1); g.uniform2f(U('Schirm'), c.width, c.height);
      g.clearColor(.45, .42, .38, 1); g.clear(g.COLOR_BUFFER_BIT | g.DEPTH_BUFFER_BIT); g.enable(g.DEPTH_TEST); g.blendFunc(g.SRC_ALPHA, g.ONE_MINUS_SRC_ALPHA);
      const male = (was, pos, nn, a, b, idx) => { [['p', pos, 3], ['q', nn, 3], ['a', a, 2], ['b', b, b && b.length === pos.length ? 3 : 2]].forEach(([n, x, z]) => { const l = g.getAttribLocation(P, n); if (l < 0) return; if (!x) { g.disableVertexAttribArray(l); g.vertexAttrib3f(l, 0, 0, 0); return; } g.bindBuffer(g.ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ARRAY_BUFFER, x, g.STATIC_DRAW); g.enableVertexAttribArray(l); g.vertexAttribPointer(l, z, g.FLOAT, false, 0, 0); }); g.bindBuffer(g.ELEMENT_ARRAY_BUFFER, g.createBuffer()); g.bufferData(g.ELEMENT_ARRAY_BUFFER, idx, g.STATIC_DRAW); g.uniform1i(U('Was'), was); g.drawElements(g.TRIANGLES, idx.length, g.UNSIGNED_INT, 0); };
      male(2, dreh(f(d.sp)), dreh(f(d.sn)), f(d.sw), null, it(d.si));
      d.felsrot = 1; const fe = teil(d.fels); d.felsrot = 0; male(3, fe[0], fe[1], null, fe[4], fe[3]);
      male(0, dreh(f(d.p)), dreh(f(d.n)), f(d.t), zwei(f(d.f)), it(d.i));
      // das fertige Bild ohne Wasserfall ist die Szenenfarbe, durch die der Wasserfall bricht
      g.activeTexture(g.TEXTURE1); g.bindTexture(g.TEXTURE_2D, g.createTexture()); g.copyTexImage2D(g.TEXTURE_2D, 0, g.RGBA8, 0, 0, c.width, c.height, 0); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_MIN_FILTER, g.LINEAR); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_S, g.CLAMP_TO_EDGE); g.texParameteri(g.TEXTURE_2D, g.TEXTURE_WRAP_T, g.CLAMP_TO_EDGE); g.activeTexture(g.TEXTURE0);
      g.enable(g.BLEND); const wa = teil(d.fall); male(1, wa[0], wa[1], wa[2], wa[4], wa[3]); g.disable(g.BLEND);
      const e = g.getError(); if (e) console.log('GL', e); return c.toDataURL('image/jpeg', .93);
    }, [FS, VS, { wald: fs.readFileSync(path.join(__dirname, 'out/wald.png')).toString('base64'), foto: fs.readFileSync(AE + 'Rohdaten/Deko/T_Stein_grau_farbe.jpg').toString('base64'), sp: L('sand_p.bin'), sn: L('sand_n.bin'), sw: L('sand_w.bin'), si: L('sand_i.bin'), p: L('bach_p.bin'), n: L('bach_n.bin'), t: L('bach_t.bin'), f: L('bach_f.bin'), i: L('bach_i.bin'), fels: glb('SM_Bachfels'), fall: glb('SM_Wasserfall') }, von, nach, br, [fz, fx, fy], [az, ax, ay], +(process.argv[3] || 1.3)]);
    fs.writeFileSync(process.argv[2] + '_' + name + '.jpg', Buffer.from(url.split(',')[1], 'base64'));
  }
  await b.close();
})().catch(e => { console.log(String(e).slice(0, 2500)); process.exit(1); });
