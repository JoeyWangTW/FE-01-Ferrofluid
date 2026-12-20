// Browser port of Ferrofluid/Relief.h, using the project's actual samples.
// A single field holds reference particles, mesh radii, MatCap, and audio trace.
async function loadField() {
  const response = await fetch("field.bin");
  if (!response.ok) throw new Error("Missing field data");
  const bytes = await new Response(
    response.body.pipeThrough(new DecompressionStream("deflate")),
  ).arrayBuffer();
  if (bytes.byteLength !== 2923100) throw new Error("Unexpected field size");
  const particles = new Uint8Array(bytes, 108392, 2649108);
  for (let i = 14476 * 3; i < particles.length; i++) particles[i] += particles[i - 14476 * 3];
  return bytes;
}
function renderer(unpacked) {
  const radii = new Uint8Array(unpacked, 0, 74400),
    data = new DataView(unpacked);
  const cs = new Float32Array(unpacked, 107424, 96),
    sn = new Float32Array(unpacked, 107808, 96);
  const hor = new Float32Array(unpacked, 108192, 25),
    vert = new Float32Array(unpacked, 108292, 25);
  const particles = new Uint8Array(unpacked, 108392, 2649108),
    stride = 14476 * 3;
  const runs = [
    radii,
    new Uint8Array(unpacked, 2757500, 74400),
    new Uint8Array(unpacked, 2831900, 74400),
  ];
  const gloss = new Uint32Array(16384),
    paper = new Uint32Array(128);
  const pack = (r, g, b) => (255 << 24) | (b << 16) | (g << 8) | r;
  const rgb = (w) => pack((w >> 11) << 3, ((w >> 5) & 63) << 2, (w & 31) << 3);
  for (let i = 0; i < gloss.length; i++) gloss[i] = rgb(data.getUint16(74400 + i * 2));
  for (let i = 0; i < 128; i++) paper[i] = rgb(data.getUint16(107168 + i * 2));
  const f = Math.fround,
    int = Math.trunc,
    clamp = (x, m) => Math.max(0, Math.min(m, x));
  const make = (w, h) => {
    const a = document.createElement("canvas");
    a.width = w;
    a.height = h;
    return a;
  };
  const clean = make(320, 240),
    flat = clean.getContext("2d");
  const screen = make(320, 240),
    lcd = screen.getContext("2d"),
    img = lcd.createImageData(320, 240),
    pixels = new Uint32Array(img.data.buffer);
  const lut = make(128, 128),
    lib = lut.getContext("2d"),
    map = lib.createImageData(128, 128);
  new Uint32Array(map.data.buffer).set(gloss);
  lib.putImageData(map, 0, 0);
  const sample = new Int16Array(76800),
    depth = new Uint8Array(76800);
  const verts = Array.from({ length: 2400 }, () => ({ x: 0, y: 0, z: 0, X: 0, Y: 0, Z: 0, u: 0, v: 0 }));
  const mesh = make(960, 720),
    grid = mesh.getContext("2d"),
    gridImg = grid.createImageData(960, 720),
    meshPixels = new Uint32Array(gridImg.data.buffer),
    meshZ = new Uint8Array(960 * 720);
  let oy, tilt, up;
  const theme = {
    dots: ["#f0924f", "#ff813b", "#fc7329", "#fd691e", "#f3560d", "#e74e07", "#d44103", "#b73900"],
    ramp: Array.from({ length: 256 }, (_, i) => pack(220 - i * 0.81, 236 - i * 0.69, 241 - i * 0.58)),
  };
  // Expand the 25 × 96 radial samples. Interpolate in time, then across runs.
  // The camera and the lighting operate on this geometry independently.
  function geometry(ms, top, mix = 0, rotation = 0) {
    const m = Math.min(1, Math.floor(mix)),
      blend = mix - m,
      ca = Math.cos(rotation),
      sa = Math.sin(rotation);
    tilt = f(top ? 0.985 : 0.48);
    up = f(Math.sqrt(f(1 - f(tilt * tilt))));
    oy = top ? 122 : 149;
    const t = ms / 40,
      j = Math.min(29, Math.floor(t)),
      w = f(t - j);
    for (let k = 0; k < 25; k++)
      for (let i = 0; i < 96; i++) {
        const n = k * 96 + i,
          l = j * 2400 + n,
          p = verts[n];
        const a = runs[m],
          b = runs[m + 1];
        const left = f(a[l] + f(w * (a[l + 2400] - a[l]))),
          right = f(b[l] + f(w * (b[l + 2400] - b[l])));
        const rad = 0.5 * f(left + blend * (right - left)),
          h = f(rad * hor[k]),
          v = f(rad * vert[k]),
          y = f(h * (sn[i] * ca + cs[i] * sa));
        p.x = f(h * (cs[i] * ca - sn[i] * sa));
        p.y = f(f(tilt * y) - f(up * v));
        p.z = f(f(up * y) + f(tilt * v));
        p.X = 640 + int(4 * p.x);
        p.Y = oy * 4 + int(4 * p.y);
        p.Z = 128 + int(p.z);
      }
    for (let k = 0; k < 25; k++)
      for (let i = 0; i < 96; i++) {
        let n = k * 96 + i,
          p = verts[n],
          x = 0,
          y = -up,
          z = tilt;
        if (k) {
          const a = verts[k === 24 ? n : n + 96],
            b = verts[n - 96],
            c = verts[96 * k + ((i + 1) % 96)],
            d = verts[96 * k + ((i + 95) % 96)];
          const X = f(a.x - b.x),
            Y = f(a.y - b.y),
            Z = f(a.z - b.z),
            U = f(c.x - d.x),
            V = f(c.y - d.y),
            W = f(c.z - d.z);
          x = f(f(Y * W) - f(Z * V));
          y = f(f(Z * U) - f(X * W));
          z = f(f(X * V) - f(Y * U));
        }
        const scale = f(62 / f(Math.sqrt(f(f(f(f(0.00001) + f(x * x)) + f(y * y)) + f(z * z)))));
        p.u = int(f(x * scale));
        p.v = int(f(y * scale));
      }
  }
  // Integer edge tests, depth and 128 × 128 material lookup as in the device.
  function triangle(a, b, c) {
    const bx = b.X - a.X,
      by = b.Y - a.Y,
      cx = c.X - a.X,
      cy = c.Y - a.Y,
      D = bx * cy - by * cx;
    if (D <= 0) return;
    let l = (Math.min(a.X, b.X, c.X) + 3) >> 2,
      h = Math.max(a.X, b.X, c.X) >> 2;
    const t = (Math.min(a.Y, b.Y, c.Y) + 3) >> 2,
      e = Math.max(a.Y, b.Y, c.Y) >> 2;
    for (let y = t; y <= e; y++) {
      let u = (4 * l - a.X) * cy - (4 * y - a.Y) * cx,
        v = (4 * y - a.Y) * bx - (4 * l - a.X) * by;
      for (let x = l; x <= h; x++, u += 4 * cy, v -= 4 * by) {
        if ((u | v | (D - u - v)) < 0) continue;
        const idx = y * 320 + x,
          z = a.Z + int(((b.Z - a.Z) * u + (c.Z - a.Z) * v) / D);
        if (z <= depth[idx]) continue;
        const s = 64 + a.u + int(((b.u - a.u) * u + (c.u - a.u) * v) / D);
        const q = 64 + a.v + int(((b.v - a.v) * u + (c.v - a.v) * v) / D);
        depth[idx] = z;
        sample[idx] = q * 128 + s;
        pixels[idx] = gloss[sample[idx]];
      }
    }
  }
  function raster(ms, top, mode, mix, angle) {
    const wire = mode === 0 || mode === 2;
    geometry(ms, top, mix, angle);
    depth.fill(0);
    sample.fill(-1);
    for (let y = 0; y < 240; y++)
      for (let x = 0; x < 320; x++) {
        const u = x - 160,
          v = y - oy - 3,
          j = 239 - y,
          d = (u - 8) * (u - 8) + v * v * (top ? 1 : 4),
          a = clamp((11700 - d) >> 6, 142);
        pixels[y * 320 + x] =
          paper[
            clamp(((a * a) >> 8) + (((x * 37 + j * 73) ^ (x * j)) & 7) + ((u * u + v * v) >> 13), 127)
          ];
      }
    if (wire) {
      meshPixels.fill(0);
      meshZ.fill(0);
    }
    for (let k = 1; k < 25; k++)
      for (let i = 0; i < 96; i++) {
        const j = (i + 1) % 96,
          m = k * 96,
          a = verts[m - 96 + i],
          b = verts[m + i],
          c = verts[m + j],
          d = verts[m - 96 + j];
        triangle(a, b, c);
        if (k > 1) triangle(a, c, d);
        if (wire) {
          wireTri(a, b, c);
          if (k > 1) wireTri(a, c, d);
        }
      }
    lcd.putImageData(img, 0, 0);
    if (wire) grid.putImageData(gridImg, 0, 0);
    if (mode === 0 || mode === 3) {
      for (let i = 0; i < 76800; i++) if (!depth[i]) pixels[i] = 0;
      flat.putImageData(img, 0, 0);
    }
  }
  // Higher-resolution wireframe for the teaching overlay only.
  function wireTri(a, b, c) {
    const ax = a.X * 0.75,
      ay = a.Y * 0.75,
      bx = b.X * 0.75 - ax,
      by = b.Y * 0.75 - ay,
      cx = c.X * 0.75 - ax,
      cy = c.Y * 0.75 - ay,
      D = bx * cy - by * cx;
    if (D <= 0) return;
    const A = 1 / Math.hypot(bx, by),
      B = 1 / Math.hypot(cx, cy),
      C = 1 / Math.hypot(bx - cx, by - cy);
    const l = Math.ceil(ax + Math.min(0, bx, cx)),
      h = ax + Math.max(0, bx, cx),
      t = Math.ceil(ay + Math.min(0, by, cy)),
      e = ay + Math.max(0, by, cy);
    for (let y = t; y <= e; y++) {
      let u = (l - ax) * cy - (y - ay) * cx,
        v = (y - ay) * bx - (l - ax) * by;
      for (let x = l; x <= h; x++, u += cy, v -= by) {
        let w = D - u - v;
        if (u < 0 || v < 0 || w < 0) continue;
        const i = y * 960 + x,
          z = Math.round((a.Z * w + b.Z * u + c.Z * v) / D);
        if (z < meshZ[i]) continue;
        meshZ[i] = z;
        const dist = Math.min(u * B, v * A, w * C),
          lum = (a.u + a.v) * 0.0018 + 0.28;
        meshPixels[i] = theme.ramp[clamp(int(255 * (lum + 0.72 * Math.max(0, 1 - dist / 1.55))), 255)];
      }
    }
  }
  function cloud(ctx, ms, cut) {
    const k = Math.min(59, Math.floor(ms / 20)),
      a = ms / 20 - k,
      b = 1 - a,
      p = particles;
    for (let j = k * stride; j < (k + 1) * stride; j += 3) {
      const x = (p[j] * b + p[j + stride] * a - 128) * 1.2,
        y = (p[j + 1] * b + p[j + 1 + stride] * a - 128) * 1.2,
        z = (p[j + 2] * b + p[j + 2 + stride] * a - 128) * 1.2;
      if (cut && x > -22) continue;
      const d = clamp(int(3 + (up * y + tilt * z) * 0.046), 7);
      ctx.fillStyle = theme.dots[d];
      ctx.globalAlpha = 0.56 + 0.05 * d;
      ctx.beginPath();
      ctx.arc(160 + x, oy + tilt * y - up * z, 0.34 + d * 0.055, 0, 6.284);
      ctx.fill();
    }
    ctx.globalAlpha = 1;
  }
  return { screen, clean, mesh, lut, raster, cloud, geometry, sample, pixels };
}
