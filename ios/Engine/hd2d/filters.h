// The picture filters known from the emulators of the nineties, written anew for this renderer.
// Two kinds: those that refine the drawings pixel by pixel (they work on textures, so also in the 3D view), and the
// look of an old television, which comes last over the whole picture.

// Every pixel of a drawing is divided into 2 x 2, 3 x 3 or 4 x 4 smaller ones. uRefine: see Hd2dPrefs.refine.
#define HD2D_REFINE_GLSL \
  "\n" \
  "uniform int uRefine;\n" \
  "vec4 rfAt(sampler2D t, ivec2 p, vec4 lim) {  // colours are weighted with their cover\n" \
  "  vec4 c = texelFetch(t, clamp(p, ivec2(lim.xy), ivec2(lim.zw) - 1), 0);\n" \
  "  return vec4(c.rgb * c.a, c.a);\n" \
  "}\n" \
  "bool rfSame(vec4 a, vec4 b) { return all(lessThan(abs(a - b), vec4(0.012))); }\n" \
  "// Close enough for the eye: brightness counts far more than the tint.\n" \
  "bool rfLike(vec4 a, vec4 b) {\n" \
  "  vec3 d = a.rgb - b.rgb;\n" \
  "  return abs(a.a - b.a) < 0.3 && abs(dot(d, vec3(0.299, 0.587, 0.114))) < 0.13 && abs(dot(d, vec3(-0.169, -0.331, 0.5))) < 0.05 && abs(dot(d, vec3(0.5, -0.419, -0.081))) < 0.05;\n" \
  "}\n" \
  "// Four pixels a b / c d cross in two colours, a = d and b = c. Which of them is the line and which the ground? The rarer one is the line.\n" \
  "bool rfRare(sampler2D t, ivec2 i, vec4 a, vec4 b, vec4 lim) {\n" \
  "  int na = 0, nb = 0;\n" \
  "  for (int k = 0; k < 8; k++) {\n" \
  "    ivec2 o = k == 0 ? ivec2(0, -1) : k == 1 ? ivec2(1, -1) : k == 2 ? ivec2(-1, 0) : k == 3 ? ivec2(2, 0) : k == 4 ? ivec2(-1, 1) : k == 5 ? ivec2(2, 1) : k == 6 ? ivec2(0, 2) : ivec2(1, 2);\n" \
  "    vec4 n = rfAt(t, i + o, lim);\n" \
  "    if (rfSame(n, a)) na++;\n" \
  "    if (rfSame(n, b)) nb++;\n" \
  "  }\n" \
  "  return na <= nb;\n" \
  "}\n" \
  "// 2 x 2: lines at an angle are carried on, all else between two pixels becomes their mixture.\n" \
  "vec4 rfScale(sampler2D t, vec2 p, vec4 lim) {\n" \
  "  ivec2 i = ivec2(floor(p));\n" \
  "  vec2 f = fract(p);\n" \
  "  int kind = uRefine - 3;\n" \
  "  if (kind == 0) {  // the pixel itself, the half steps to the right and below, and the one across\n" \
  "    vec4 a = rfAt(t, i, lim), b = rfAt(t, i + ivec2(1, 0), lim), c = rfAt(t, i + ivec2(0, 1), lim), d = rfAt(t, i + ivec2(1, 1), lim);\n" \
  "    bool right = f.x >= 0.5, down = f.y >= 0.5, ad = rfSame(a, d), bc = rfSame(b, c);\n" \
  "    if (!right && !down) return a;\n" \
  "    if (right && down) {\n" \
  "      if (ad && bc) return rfRare(t, i, a, b, lim) ? a : b;\n" \
  "      return ad ? a : bc ? b : (a + b + c + d) * 0.25;\n" \
  "    }\n" \
  "    // On the way to one neighbour: when the line runs on over there, the half step belongs to it.\n" \
  "    vec4 to = right ? b : c;\n" \
  "    ivec2 on = right ? ivec2(1, 0) : ivec2(0, 1), side = on.yx;\n" \
  "    if (rfSame(a, to)) return a;\n" \
  "    bool mine = rfSame(a, rfAt(t, i + on + side, lim)) && rfSame(a, rfAt(t, i + on - side, lim)) && !rfSame(a, rfAt(t, i + on * 2, lim));\n" \
  "    bool its = rfSame(to, rfAt(t, i + side, lim)) && rfSame(to, rfAt(t, i - side, lim)) && !rfSame(to, rfAt(t, i - on, lim));\n" \
  "    return mine && !its ? a : its && !mine ? to : (a + to) * 0.5;\n" \
  "  }\n" \
  "  // The other two look at the four pixels around the nearest corner, so everything is mixed, one of them more than the other.\n" \
  "  ivec2 o = ivec2(f.x < 0.5 ? -1 : 1, f.y < 0.5 ? -1 : 1);\n" \
  "  vec4 e = rfAt(t, i, lim), h = rfAt(t, i + ivec2(o.x, 0), lim), v = rfAt(t, i + ivec2(0, o.y), lim), d = rfAt(t, i + o, lim);\n" \
  "  bool hv = rfSame(h, v), ed = rfSame(e, d);\n" \
  "  if (hv && ed) {\n" \
  "    if (rfSame(e, h)) return e;\n" \
  "    return rfRare(t, i + min(o, ivec2(0)), e, h, lim) ? e : (e + h) * 0.5;\n" \
  "  }\n" \
  "  if (hv) return kind == 1 ? (e + h) * 0.5 : e * 0.375 + h * 0.625;   // a corner between two pixels of one line is filled\n" \
  "  if (ed) return kind == 1 ? e : e * 0.75 + (h + v) * 0.125;\n" \
  "  return kind == 1 ? e * 0.75 + (h + v) * 0.125 : e * 0.5 + (h + v) * 0.1875 + d * 0.125;\n" \
  "}\n" \
  "// 2 x 2, 3 x 3 or 4 x 4: looks for the edge that runs through the pixel, level, upright, at 45 degrees or half as steep,\n" \
  "// and cuts the pixel along it. Colours that are close to each other flow into each other.\n" \
  "vec4 rfEdges(sampler2D t, vec2 p, float n, vec4 lim) {\n" \
  "  ivec2 i = ivec2(floor(p));\n" \
  "  vec2 f = (floor(fract(p) * n) + 0.5) / n;\n" \
  "  ivec2 o = ivec2(f.x < 0.5 ? -1 : 1, f.y < 0.5 ? -1 : 1);\n" \
  "  vec2 q = abs(f - 0.5) + 0.5;  // from the middle of the pixel (0.5) to the corner (1)\n" \
  "  if (abs(f.x - 0.5) < 0.01 && abs(f.y - 0.5) < 0.01) return rfAt(t, i, lim);\n" \
  "  vec4 e = rfAt(t, i, lim), h = rfAt(t, i + ivec2(o.x, 0), lim), v = rfAt(t, i + ivec2(0, o.y), lim), d = rfAt(t, i + o, lim);\n" \
  "  bool eh = rfLike(e, h), ev = rfLike(e, v), ed = rfLike(e, d);\n" \
  "  if (!eh && !ev && rfLike(h, v)) {\n" \
  "    bool cut = true;\n" \
  "    if (ed) cut = !rfRare(t, i + min(o, ivec2(0)), e, h, lim);\n" \
  "    else {  // the corner of something large and square stays a corner\n" \
  "      vec4 h2 = rfAt(t, i + ivec2(o.x, -o.y), lim), v2 = rfAt(t, i + ivec2(-o.x, o.y), lim);\n" \
  "      vec4 h3 = rfAt(t, i + ivec2(0, -o.y), lim), v3 = rfAt(t, i + ivec2(-o.x, 0), lim);\n" \
  "      vec4 h4 = rfAt(t, i + ivec2(0, -2 * o.y), lim), v4 = rfAt(t, i + ivec2(-2 * o.x, 0), lim);\n" \
  "      if (rfLike(h2, h) && rfLike(v2, v) && rfLike(h3, e) && rfLike(v3, e) && rfLike(h4, e) && rfLike(v4, e)\n" \
  "          && rfLike(rfAt(t, i + ivec2(o.x, -2 * o.y), lim), h) && rfLike(rfAt(t, i + ivec2(-2 * o.x, o.y), lim), v)) cut = false;\n" \
  "    }\n" \
  "    if (cut) {\n" \
  "      bool flat_ = rfLike(v, rfAt(t, i + ivec2(-o.x, o.y), lim)) && !rfLike(h, rfAt(t, i + ivec2(o.x, -o.y), lim));\n" \
  "      bool steep = rfLike(h, rfAt(t, i + ivec2(o.x, -o.y), lim)) && !rfLike(v, rfAt(t, i + ivec2(-o.x, o.y), lim));\n" \
  "      float over = flat_ ? q.y + 0.5 * q.x - 1.2 : steep ? q.x + 0.5 * q.y - 1.2 : q.x + q.y - 1.5;\n" \
  "      float cover = clamp(over * n * 0.7 + 0.5, 0.0, 1.0);\n" \
  "      return mix(e, (h + v) * 0.5, cover);\n" \
  "    }\n" \
  "    return e;\n" \
  "  }\n" \
  "  vec2 w = q - 0.5;\n" \
  "  vec4 hh = eh ? h : e, vv = ev ? v : e, dd = ed ? d : eh ? h : ev ? v : e;\n" \
  "  return mix(mix(e, hh, w.x), mix(vv, dd, w.x), w.y);\n" \
  "}\n" \
  "// p in pixels of the drawing, only those inside of lim belong to it. Gives colours weighted with their cover.\n" \
  "vec4 refine(sampler2D t, vec2 p, vec4 lim) {\n" \
  "  vec4 own = rfAt(t, ivec2(floor(p)), lim), c;\n" \
  "  if (own.a > 0.9 && own.a < 0.998) return own;  // a mark, no drawing\n" \
  "  if (uRefine < 3) {\n" \
  "    vec2 at = uRefine == 1 ? floor(p * 2.0) * 0.5 : p - 0.5;  // the pixels and the half steps between them, or without steps\n" \
  "    ivec2 b = ivec2(floor(at));\n" \
  "    vec2 f = fract(at);\n" \
  "    c = mix(mix(rfAt(t, b, lim), rfAt(t, b + ivec2(1, 0), lim), f.x), mix(rfAt(t, b + ivec2(0, 1), lim), rfAt(t, b + ivec2(1, 1), lim), f.x), f.y);\n" \
  "  } else c = uRefine < 6 ? rfScale(t, p, lim) : rfEdges(t, p, float(uRefine - 4), lim);\n" \
  "  return c.a > 0.9 ? c / c.a : c;\n" \
  "}\n"

#ifdef HD2D_FILTERS_CODE
// The original picture, refined.
static const char kFlatFs[] = R"(#version 330 core
in vec2 uv; out vec4 o; uniform sampler2D uTex;
)" HD2D_REFINE_GLSL R"(
void main() {
  vec2 size = vec2(textureSize(uTex, 0)), p = vec2(uv.x, 1.0 - uv.y) * size;
  if (uRefine == 0 || size.y > 400.0) o = texelFetch(uTex, ivec2(min(p, size - 1.0)), 0);
  else o = refine(uTex, p, vec4(0, 0, size));
  o.a = 1.0;
}
)";

// An old television. The colours travel as a wave on top of the brightness, one wave for every 1.5 pixels, a third of a
// wave later in every line. The set cannot take both apart again completely: fine patterns get coloured edges, colours run.
static const char kTvFs[] = R"(#version 330 core
in vec2 uv; out vec4 o;
uniform sampler2D uTex; uniform vec2 uSize, uFrom;   // of the picture, and where its first line begins
uniform float uWide;                                 // how many pixels of the screen one of this pass covers, level
uniform float uLine;                                 // height of a line on the screen
uniform int uSignal, uScan, uGrey;                   // 1 composite, 2 s-video, 3 rgb, 4 black and white; how dark the gaps are
uniform float uSat, uHue, uContrast, uLight, uEdge;  // -1 to 1
const mat3 kYiq = mat3(0.299, 0.596, 0.211, 0.587, -0.274, -0.523, 0.114, -0.322, 0.312);
const mat3 kRgb = mat3(1.0, 1.0, 1.0, 0.956, -0.272, -1.106, 0.621, -0.647, 1.703);
void main() {
  vec2 at = vec2(gl_FragCoord.x * uWide, uSize.y - gl_FragCoord.y) - uFrom;
  vec3 c = textureLod(uTex, uv, 0.0).rgb;
  if (uSignal > 0) {
    const float kStep = 0.375, kWave = 6.2831853 / 1.5;
    float line = floor(at.y / uLine), x = at.x / uLine, late = line * 2.0943951;
    vec3 sum = vec3(0), all = vec3(0);
    vec2 sharp = vec2(0), left = vec2(0);
    for (int k = -10; k <= 10; k++) {
      float d = float(k) * kStep;
      vec3 s = kYiq * textureLod(uTex, vec2(uv.x + d * uLine / uSize.x, uv.y), 0.0).rgb;
      float turn = (x + d) * kWave + late;
      vec2 wave = vec2(cos(turn), sin(turn));
      vec3 w;
      if (uSignal == 3) {  // three wires, only a little soft
        float n = max(1.0 - abs(d) / 0.75, 0.0);
        w = vec3(n);
      } else {
        w.x = max(1.0 - abs(d) / 1.5, 0.0);  // over exactly two waves: what is even in it has no colour left
        w.yz = vec2(0.5 + 0.5 * cos(d * 0.7853982));
        if (uSignal != 2) {
          float both = s.x + dot(s.yz, wave);
          s = vec3(both, 2.0 * both * wave);
        }
      }
      float near = max(1.0 - abs(d) / 0.5, 0.0);
      sharp += vec2(s.x * near, near), left += wave * near;
      sum += s * w, all += w;
    }
    vec3 yiq = sum / all;
    float fine = uSignal == 2 ? 0.45 : uSignal == 3 ? 0.25 : 0.30;
    // The colour that was found is taken out of the fine picture again. So only edges keep the pattern, not whole planes.
    if (uSignal == 1 || uSignal == 4) sharp.x -= dot(yiq.yz, left);
    yiq.x += (sharp.x / sharp.y - yiq.x) * (fine + 0.6 * uEdge);
    float a = uHue * 0.7853982, sa = sin(a), ca = cos(a);
    yiq.yz = vec2(yiq.y * ca - yiq.z * sa, yiq.y * sa + yiq.z * ca) * (uSignal == 4 ? 0.0 : 1.0 + uSat);
    yiq.x = (yiq.x - 0.5) * (1.0 + 0.5 * uContrast) + 0.5 + 0.3 * uLight;
    c = clamp(kRgb * yiq, 0.0, 1.0);
  }
  if (uGrey > 0) c = vec3(dot(c, vec3(0.299, 0.587, 0.114)));
  if (uScan > 0) {  // the lower half of every line is darker, exact to a part of a pixel
    float high = max(uLine, 2.0), a = at.y - 0.5, b = at.y + 0.5;
    float whole = (floor(b / high) - floor(a / high)) * 0.5 * high + max(mod(b, high) - 0.5 * high, 0.0) - max(mod(a, high) - 0.5 * high, 0.0);
    c *= 1.0 - whole * (uScan == 1 ? 0.25 : uScan == 2 ? 0.5 : 1.0);
  }
  o = vec4(c, 1);
}
)";

// Light that spreads in the glass: made small first, then blurred level and upright.
static const char kSpreadFs[] = R"(#version 330 core
in vec2 uv; out vec4 o; uniform sampler2D uTex; uniform vec2 uStep; uniform int uSmall;
void main() {
  vec3 c = vec3(0);
  if (uSmall > 0) {
    for (int i = 0; i < 4; i++) { vec3 t = textureLod(uTex, uv + uStep * vec2(i % 2 * 2 - 1, i / 2 * 2 - 1), 0.0).rgb; c += t * t * 0.25; }
  } else {
    float all = 0.0;
    for (int i = -7; i <= 7; i++) { float w = exp(-float(i * i) / 18.0); c += textureLod(uTex, uv + uStep * float(i), 0.0).rgb * w, all += w; }
    c /= all;
  }
  o = vec4(c, 1);
}
)";

// What the beam draws: one row for every line, four columns for every dot, each soft to the sides.
static const char kBeamFs[] = R"(#version 330 core
out vec4 o; uniform sampler2D uTex; uniform vec2 uRect; uniform float uFirst, uLine, uSoft;
void main() {
  vec2 at = vec2(gl_FragCoord.x * uLine * 0.25, uFirst + (gl_FragCoord.y - 1.0) * uLine);  // the middle of the line, from the top
  vec3 c = vec3(0);
  float all = 0.0;
  for (int k = -4; k <= 4; k++) {
    float d = float(k) * 0.25, w = exp(-d * d / (2.0 * uSoft * uSoft));
    for (int j = -1; j <= 1; j++) {
      vec2 u = (at + vec2(d, float(j) * 0.3) * uLine) / uRect;
      vec3 t = textureLod(uTex, vec2(u.x, 1.0 - u.y), 0.0).rgb;
      c += t * t * w, all += w;
    }
  }
  o = vec4(c / all, 1);
}
)";

// The tube itself: bent glass with round corners, lines drawn by a beam that grows with the brightness, stripes of
// red, green and blue, and a dark frame that mirrors the picture a little. Light is added up as light, so squared.
static const char kTubeFs[] = R"(#version 330 core
out vec4 o;
uniform sampler2D uBeam, uSpread;
uniform int uFine;                          // 1: weaker stripes and lines
uniform vec2 uSize, uRectAt, uRect, uBend;   // the window, the picture in it, how much the glass is bent
uniform float uFirst, uLine, uGap, uRound;   // where the first line begins, its height, how dark the gaps are, the corners
void main() {
  vec2 at = vec2(gl_FragCoord.x, uSize.y - gl_FragCoord.y);
  vec2 q = (at - uRectAt) / uRect * 2.0 - 1.0, p = q * (1.0 + uBend * q.yx * q.yx);
  vec2 far = abs(p) * uRect * 0.5 - uRect * 0.5 + uRound;
  float d = length(max(far, 0.0)) + min(max(far.x, far.y), 0.0) - uRound;  // pixels to the edge of the picture
  vec3 c = vec3(0);
  if (d < 1.0) {
    vec2 u = p * 0.5 + 0.5, dot_ = uLine / uRect;
    // Each line is a row of glowing spots, wide where it is bright, narrow where it is dark. The light as a whole stays.
    float off = p.x * abs(p.x) * 0.22 * dot_.x, y = (u.y * uRect.y - uFirst) / uLine, row = floor(y), side = fract(y) < 0.5 ? -1.0 : 1.0;
    float rows = float(textureSize(uBeam, 0).y);
    vec3 mean = vec3(0);
    for (int k = 0; k < 2; k++) {
      float at_ = row + float(k) * side, v = (at_ + 1.5) / rows, far_ = abs(y - at_ - 0.5);
      // The three colours do not meet exactly at the sides.
      vec3 t = vec3(textureLod(uBeam, vec2(u.x + off, v), 0.0).r, textureLod(uBeam, vec2(u.x, v), 0.0).g, textureLod(uBeam, vec2(u.x - off, v), 0.0).b);
      vec3 wide = mix(vec3(uFine > 0 ? 0.27 : 0.20), vec3(uFine > 0 ? 0.40 : 0.31), sqrt(clamp(t, 0.0, 1.0)));
      c += t * exp(-far_ * far_ / (2.0 * wide * wide)) / (wide * 2.5066);
      mean += t * (k == 0 ? 1.0 - far_ : far_);
    }
    c = mix(mean, c, uGap);
    // The mask: spots of red, green and blue. They stay on the pixels of the screen, bent ones would shimmer. In every
    // other line they are shifted by half, so the spots of two lines lie between each other.
    float light = clamp(dot(mean, vec3(0.3, 0.6, 0.1)), 0.0, 1.0), n = uSize.y < 1500.0 ? 1.0 : 2.0;
    float a = uFine > 0 ? 0.30 * (1.0 - 0.55 * light) : 0.62 * (1.0 - 0.45 * light);
    float shift = uFine > 0 || mod(row, 2.0) < 0.5 ? 0.0 : floor(n * 1.5);
    int stripe = int(mod(floor((gl_FragCoord.x + shift) / n), 3.0));
    c *= stripe == 0 ? vec3(1.0 + 2.0 * a, 1.0 - a, 1.0 - a) : stripe == 1 ? vec3(1.0 - a, 1.0 + 2.0 * a, 1.0 - a) : vec3(1.0 - a, 1.0 - a, 1.0 + 2.0 * a);
    c = c * (uFine > 0 ? 1.04 : 1.12) + textureLod(uSpread, vec2(u.x, 1.0 - u.y), 0.0).rgb * (uFine > 0 ? 0.16 : 0.24);
    vec2 e = u * (1.0 - u) * 4.0;
    c *= mix(0.62, 1.0, pow(clamp(e.x * e.y, 0.0, 1.0), 0.22));
  }
  if (d > -1.0) {
    vec2 m = clamp(p, -1.0, 1.0) * 2.0 - p;
    vec3 frame = vec3(0.0022, 0.0022, 0.0026) + textureLod(uSpread, vec2(m.x, -m.y) * 0.5 + 0.5, 0.0).rgb * 0.10 * exp(-max(d, 0.0) / (uRect.y * 0.035)) * smoothstep(0.0, uRect.y * 0.006, d);
    c = mix(c, frame, clamp(d * 0.5 + 0.5, 0.0, 1.0));
  }
  float grain = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
  o = vec4(sqrt(clamp(c, 0.0, 1.0)) + grain / 255.0, 1);
}
)";
#endif
