  // Part of class Effects: every dungeon has a mood of its own.
  static constexpr int kPalaces = 14, kMore = 2;  // many of them are not above the floor of the room
  struct PalaceLook { float r, g, b; };  // what its light does to the colours
  static PalaceLook Look(int palace) {
    static const PalaceLook k[kPalaces] = {
      { 0.94f, 0.98f, 1.00f },  // the sewers
      { 1.00f, 1.00f, 0.98f },  // Hyrule Castle
      { 1.05f, 1.02f, 0.92f },  // Eastern Palace: old, warm stone
      { 1.07f, 1.00f, 0.90f },  // Desert Palace: the heat of the sand
      { 0.97f, 0.90f, 1.04f },  // the tower of the castle: Agahnim's magic
      { 0.92f, 1.02f, 1.04f },  // Swamp Palace: damp
      { 0.90f, 0.86f, 1.02f },  // Palace of Darkness
      { 0.96f, 1.03f, 0.92f },  // Misery Mire: poison
      { 1.00f, 0.94f, 1.00f },  // Skull Woods
      { 0.90f, 1.00f, 1.10f },  // Ice Palace
      { 0.98f, 0.99f, 1.06f },  // Tower of Hera: high and thin air
      { 0.96f, 0.93f, 0.98f },  // Gargoyle's Domain
      { 1.10f, 0.96f, 0.86f },  // Turtle Rock: lava
      { 1.00f, 0.90f, 1.04f },  // Ganon's Tower
    };
    return k[palace < 0 || palace >= kPalaces ? 1 : palace];
  }

  // How visible something is there: only inside of the room, a little less close to Link, in the dark only close to him.
  float Inside(float x, float y, const Vec3 &p) const {
    if (!terrain_->FloorAt(x, y)) return 0;
    const float d = std::hypot(p.x - link_.x, p.z - link_.z);
    return strength_ * std::min(0.35f + d / 50, 1.0f) * (dark_ ? std::min(std::max((110 - d) / 60, 0.0f), 1.0f) : 1.0f);
  }
  // What floats: rise in pixels per second, drift to the side. Bright ones shine by themselves.
  void Floating(int count, int first, float rise, float drift, const Tint &a, const Tint &b, float alpha, bool bright, int big = 3) {
    for (int i = 0; i < count * kMore; i++) {
      const float life = 6 + 5 * Noise(i, first), t = time_ / life + Noise(i, first + 1);
      const uint32_t turn = (uint32_t)std::floor(t);
      const float part = t - turn, old = part * life, own = 6.28f * Noise(i, turn + first + 2);
      float x, y;
      Place(i + first * 7, turn, &x, &y);
      const float from = rise < 0 ? -rise * life + 2 : rise < 1 ? 4 + 34 * Noise(i, turn + first + 3) : 1;
      x += 7 * std::sin(old * 0.7f + own) + drift * old, y += 4 * std::sin(old * 0.5f + own * 2);
      const Vec3 p = Spot(x, y, from + rise * old + 2 * std::sin(old * 0.9f + own));
      const float see = Inside(x, y, p) * std::min(std::min(part, 1 - part) * 5, 1.0f) * alpha * (bright ? 0.75f + 0.25f * std::sin(time_ * 5 + own) : 1);
      const Tint c = Noise(i, first + 4) < 0.5f ? a : b;
      const int size = i % big == 0 ? 2 : 1;
      if (bright) {
        if (size == 2) Shine(light_, Nearer(p, 5), 5, c, 0.30f * see);
        Box(light_, p, 0, 0, size, size, { c.r * glow_, c.g * glow_, c.b * glow_ }, see);
      } else Box(solid_, p, 0, 0, size, size, c, see);
    }
  }
  // Water drips from the ceiling and leaves a ring.
  void Drips(int count, const Tint &c) {
    for (int i = 0; i < count * kMore; i++) {
      const float period = 2.2f + 3.5f * Noise(i, 801), t = time_ / period + Noise(i, 802);
      const uint32_t turn = (uint32_t)std::floor(t);
      const float now = (t - turn) * period, kFall = 0.55f;
      float x, y;
      Place(i + 6100, turn / 4, &x, &y);  // some drops fall at the same place
      if (!terrain_->FloorAt(x, y)) continue;
      const float a = Inside(x, y, Spot(x, y, 0));
      if (now < kFall) {
        const float h = 95 * (1 - now * now / (kFall * kFall));
        Box(solid_, Spot(x, y, h), 0, 0, 1, 2 + (int)(3 * now / kFall), c, 0.85f * a);
      } else if (now < kFall + 0.7f) {
        const float old = (now - kFall) / 0.7f;
        Ring(x, y, 1.5f + 6 * old, c, 0.7f * a * (1 - old));
        for (int k = -1; k <= 1 && old < 0.35f; k += 2) Box(solid_, Spot(x + k * (2 + 9 * old), y, 1 + 18 * old - 50 * old * old), 0, 0, 1, 1, c, a);
      }
    }
  }
  // Sand trickles out of the ceiling and makes a small heap that is blown away again.
  void SandFalls() {
    const Tint light{ 0.93f, 0.80f, 0.50f }, dull{ 0.72f, 0.58f, 0.33f };
    for (int i = 0; i < 12; i++) {
      const float period = 9 + 5 * Noise(i, 811), t = time_ / period + Noise(i, 812);
      const uint32_t turn = (uint32_t)std::floor(t);
      const float now = (t - turn) * period, runs = 4.5f;
      float x, y;
      Place(i + 6300, turn, &x, &y);
      const float a = Inside(x, y, Spot(x, y, 0));
      if (a <= 0 || now > runs + 3) continue;
      for (int k = 0; k < 34; k++) {
        const float f = std::fmod(now * 1.5f + Noise(k, i + 813), 1.0f), born = now - f / 1.5f;
        if (born < 0 || born > runs) continue;
        Box(solid_, Spot(x + (Noise(k, i + 814) - 0.5f) * (2 + 3 * f), y, 92 * (1 - f * f)), 0, 0, 1, 1 + (f > 0.4f), k & 1 ? light : dull, 0.8f * a);
      }
      const float heap = std::min(now / 3, 1.0f) * std::min((runs + 3 - now) / 2, 1.0f);
      for (int r = 0; r < 3; r++) Box(solid_, Spot(x, y, 0.7f), -(int)(heap * (6 - 2 * r)), r - 1, (int)(heap * (6 - 2 * r)) + 1, r, r ? light : dull, 0.9f * a);
    }
  }
  // Glitter on the ice.
  void IceGlitter() {
    const Tint c{ 0.75f * glow_, 0.92f * glow_, 1.0f * glow_ };
    for (int i = 0; i < 70; i++) {
      const float period = 1.4f + 2 * Noise(i, 821), t = time_ / period + Noise(i, 822);
      const uint32_t turn = (uint32_t)std::floor(t);
      float x, y;
      Place(i + 6500, turn, &x, &y);
      const Vec3 p = Nearer(Spot(x, y, 0.9f), 3);
      const float a = Inside(x, y, p) * std::pow(std::sin((t - turn) * 3.1416f), 3.0f);
      Box(light_, p, 0, 0, 1, 1, c, a), Box(light_, p, -1, 0, 2, 1, c, 0.6f * a), Box(light_, p, 0, -1, 1, 2, c, 0.6f * a);
      if (i % 4 == 0) Box(light_, p, -3, 0, 4, 1, c, 0.4f * a), Box(light_, p, 0, -3, 1, 4, c, 0.4f * a);
    }
  }
  // Small bolts of magic that jump along the floor.
  void MagicArcs(const Tint &c) {
    for (int i = 0; i < 5; i++) {
      const float period = 3.5f + 3 * Noise(i, 831), t = time_ / period + Noise(i, 832), kLife = 0.28f;
      const uint32_t turn = (uint32_t)std::floor(t);
      const float now = (t - turn) * period;
      if (now > kLife) continue;
      float x, y;
      Place(i + 6700, turn, &x, &y);
      const uint32_t shape = turn * 31 + i + (uint32_t)(now * 18) * 7;
      for (int k = 0; k < 9; k++) {
        const Vec3 p = Spot(x + k * 3, y, 3 + 6 * Noise(shape, k));
        const float a = Inside(x + k * 3, y, p) * (1 - now / kLife);
        Box(light_, p, 0, 0, 3, 1, { c.r * glow_, c.g * glow_, c.b * glow_ }, a);
        if (k % 4 == 0) Shine(light_, Nearer(p, 6), 7, c, 0.35f * a);
      }
    }
  }

  void Haze(const Tint &c, float strength, float own = 0.13f) {
    const float ground = link_.y / kStretch;
    Layer(ground + 4, c, own), Layer(ground + 10, { c.r * 0.9f, c.g * 0.9f, c.b * 0.9f }, own + 0.31f);
    sheet_->Set("uKind", 0.0f), sheet_->Set("uStrength", strength_ * strength * (dark_ ? 0.35f : 1.0f));
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA), Flush(faces_);
  }
  void PalaceHaze(int palace) {
    switch (palace) {
    case 0: Haze({ 0.20f, 0.26f, 0.28f }, 0.16f); break;
    case 3: Haze({ 0.80f, 0.62f, 0.32f }, 0.13f); break;
    case 4: Haze({ 0.30f, 0.12f, 0.42f }, 0.15f); break;
    case 5: Haze({ 0.42f, 0.60f, 0.68f }, 0.24f); break;
    case 6: Haze({ 0.07f, 0.03f, 0.13f }, 0.36f); break;
    case 7: Haze({ 0.28f, 0.42f, 0.14f }, 0.26f); break;
    case 8: Haze({ 0.20f, 0.10f, 0.26f }, 0.16f); break;
    case 9: Haze({ 0.72f, 0.86f, 1.00f }, 0.30f); break;
    case 10: Haze({ 0.72f, 0.78f, 0.95f }, 0.10f); break;
    case 11: Haze({ 0.18f, 0.15f, 0.16f }, 0.24f); break;
    case 13: Haze({ 0.32f, 0.07f, 0.30f }, 0.13f); break;
    }
  }
  void PalaceAir(int palace, bool drift, bool details) {
    const Tint dust{ 0.78f, 0.72f, 0.60f }, grey{ 0.55f, 0.52f, 0.52f };
    switch (palace) {
    case 0: if (details) Drips(16, { 0.62f, 0.78f, 0.88f }); break;
    case 1: if (drift) Floating(34, 841, 0.4f, 1.5f, dust, grey, 0.45f, false, 9); break;
    case 2: if (drift) Floating(60, 843, 0.5f, 1.5f, { 0.95f, 0.82f, 0.45f }, { 0.75f, 0.60f, 0.30f }, 0.55f, true, 9); break;
    case 3: if (details) SandFalls(); if (drift) Floating(40, 845, 0.3f, 9, { 0.90f, 0.76f, 0.46f }, dust, 0.6f, false, 7); break;
    case 4: if (drift) Floating(44, 847, 5, 0, { 0.72f, 0.25f, 1.0f }, { 0.35f, 0.30f, 1.0f }, 0.85f, true); break;
    case 5: if (details) Drips(34, { 0.70f, 0.88f, 0.98f }); break;
    case 6: if (drift) Floating(46, 849, 3, 1, { 0.10f, 0.05f, 0.16f }, { 0.20f, 0.10f, 0.28f }, 0.85f, false, 2); break;
    case 7: if (details) Drips(12, { 0.55f, 0.78f, 0.25f }); if (drift) Floating(40, 851, 4, 1.5f, { 0.45f, 0.75f, 0.15f }, { 0.60f, 0.85f, 0.25f }, 0.55f, true, 4); break;
    case 8: if (drift) Floating(46, 853, 2.5f, 2, { 0.62f, 0.32f, 0.80f }, { 0.42f, 0.62f, 0.22f }, 0.75f, false, 2); if (drift) Floating(12, 855, 3, 0, { 0.70f, 0.30f, 0.95f }, { 0.45f, 0.80f, 0.25f }, 0.7f, true); break;
    case 9: if (drift) IceGlitter(); if (drift) Floating(46, 857, -5, 2, { 0.92f, 0.97f, 1.0f }, { 0.72f, 0.86f, 1.0f }, 0.8f, false, 5); if (details) LinkBreath(1); break;
    case 10: if (drift) Floating(46, 859, 1.5f, 6, { 0.85f, 0.88f, 1.0f }, { 1.0f, 0.90f, 0.60f }, 0.7f, true, 6); break;
    case 11: if (drift) Floating(56, 861, -3, 1, grey, dust, 0.5f, false, 6); break;
    case 12: if (drift) Floating(80, 863, 13, 3, { 1.0f, 0.50f, 0.10f }, { 0.95f, 0.22f, 0.05f }, 1, true); if (drift) Floating(30, 865, -4, 3, { 0.16f, 0.13f, 0.13f }, { 0.30f, 0.25f, 0.24f }, 0.7f, false); break;
    case 13: if (drift) Floating(50, 867, 7, 0, { 1.0f, 0.25f, 0.70f }, { 0.50f, 0.30f, 1.0f }, 0.9f, true); if (details) MagicArcs({ 0.75f, 0.45f, 1.0f }); break;
    }
  }
  // The end of a boss: sparks fly in all directions, and golden light rises for a moment.
  void Burst() {
    const float t = g_hd2d_drama.burst;
    if (t < 0) return;
    for (int i = 0; i < 110; i++) {
      const float a = 6.2832f * Noise(i, 881), v = 30 + 120 * Noise(i, 882), life = 0.8f + 1.8f * Noise(i, 883), slow = 1 - std::exp(-2.6f * t);
      if (t > life) continue;
      const float x = g_hd2d_drama.x + std::cos(a) * v * slow * 0.5f, y = g_hd2d_drama.y + std::sin(a) * v * slow * 0.36f, h = 8 + (20 + 50 * Noise(i, 884)) * t - 26 * t * t + 6 * Noise(i, 885);
      if (h < 0 || !terrain_->FloorAt(x, y)) continue;
      const Vec3 p = Spot(x, y, h);
      const float see = std::min((life - t) * 2, 1.0f);
      const Tint c = i % 3 ? Tint{ 1.0f, 0.78f, 0.30f } : Tint{ 1.0f, 0.95f, 0.75f };
      if (i % 4 == 0) Shine(light_, Nearer(p, 6), 6, c, 0.45f * see);
      Box(light_, p, 0, 0, 2, 2, { c.r * glow_, c.g * glow_, c.b * glow_ }, see);
    }
  }
  bool dark_ = false;
