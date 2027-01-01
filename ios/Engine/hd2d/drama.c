#include <math.h>
#include "hd2d/drama.h"
#include "hd2d/settings.h"
#include "src/variables.h"
#include "src/ancilla.h"
#include "src/sprite.h"

Hd2dDrama g_hd2d_drama = { 1, 0, 0, 0, 0, 0, 0, -1 };

static float g_rumble;
static int g_rumble_ms;

static void Rumble(float strength, int ms) {
  if (strength > g_rumble) g_rumble = strength;
  if (ms > g_rumble_ms) g_rumble_ms = ms;
}
float Hd2dDrama_Rumble(int *ms) {
  const float r = g_hd2d_prefs.rumble ? g_rumble : 0;
  *ms = g_rumble_ms, g_rumble = 0, g_rumble_ms = 0;
  return r;
}

static bool IsBoss(uint8 type) {
  switch (type) {
  case 0x09: case 0x53: case 0x54: case 0x7a: case 0x88: case 0x8c: case 0x92: case 0xa2: case 0xbd: case 0xcb: case 0xce: case 0xd6: case 0xd7: return true;
  }
  return false;
}
static float Ease(float t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

void Hd2dDrama_Frame(void) {
  static int room = -1, met = 1000, dying, old_bomb[10], old_hurt, old_hit[16];
  static float punch, shake, fall;
  static uint32 noise = 1;
  Hd2dDrama *d = &g_hd2d_drama;
  const bool play = main_module_index == 7 || main_module_index == 9;
  const bool talks = main_module_index == 14;  // a text or the menu: nothing goes on
  if (d->flash > 0) d->flash -= 1 / 45.0f;
  if (d->flash < 0) d->flash = 0;
  if (d->burst >= 0 && (d->burst += 1 / 60.0f) > 3) d->burst = -1;
  punch *= 0.86f, shake *= 0.88f;

  // The boss of this room: the middle of all that are left.
  float x = 0, y = 0;
  int bosses = 0, ending = 0;
  if (player_is_indoors && (play || talks)) {
    if (room != dungeon_room_index) room = dungeon_room_index, met = -1, dying = 0;
    for (int k = 0; k < 16; k++) {
      if (!IsBoss(sprite_type[k]) || (sprite_state[k] != 9 && sprite_state[k] != 4 && sprite_state[k] != 11)) continue;
      if (sprite_type[k] == 0xce && (sprite_A[k] & 0x80)) continue;  // only his beam
      const int bx = (sprite_x_lo[k] | sprite_x_hi[k] << 8) + 8, by = (sprite_y_lo[k] | sprite_y_hi[k] << 8) + 8 - sprite_z[k];
      if ((bx & ~511) != (link_x_coord & ~511) || (by & ~511) != (link_y_coord & ~511)) continue;
      x += bx, y += by, bosses++;
      if (sprite_state[k] == 4) ending++;
      if (play && sprite_hit_timer[k] > old_hit[k]) punch = 1, shake = shake > 1.3f ? shake : 1.3f, Rumble(0.55f, 130);
    }
  } else {
    room = -1;
  }
  for (int k = 0; k < 16; k++) old_hit[k] = sprite_hit_timer[k];
  if (bosses) {
    const float bx = x / bosses, by = y / bosses, soft = met < 1 ? 1 : 0.12f;
    d->x += (bx - d->x) * soft, d->y += (by - d->y) * soft;
    if (met < 0 && play && submodule_index == 0) met = 0;  // the doors are open and he is here
  }
  if (met >= 0 && met < 1000 && play) met++;
  const float sees = met < 0 ? 0 : Ease(met / 35.0f) * (1 - Ease((met - 95) / 40.0f));

  // His end: he comes closer and closer while he falls apart, then all turns white for a moment.
  const bool ends = bosses && ending == bosses;
  if (ends) dying++;
  else if (dying) {
    if (dying > 20 && !bosses) d->flash = 1, d->burst = 0, shake = 4, Rumble(1, 600);
    dying = 0;
  }
  fall += ((ends ? 1.0f : 0) - fall) * (ends ? 0.03f : 0.05f);
  if (ends && dying % 14 == 1) shake = 1.6f, Rumble(0.4f, 160);
  d->dying = fall < 0.01f ? 0 : fall;

  // Bombs, and what hurts Link.
  for (int k = 0; k < 10; k++) {
    const bool blast = play && (ancilla_type[k] == 7 || ancilla_type[k] == 0x3a) && ancilla_item_to_link[k] >= 1 && ancilla_item_to_link[k] <= 10;
    if (blast && !old_bomb[k]) { const bool big = ancilla_type[k] == 0x3a; shake = big ? 4.5f : 2.4f, Rumble(big ? 1 : 0.8f, big ? 500 : 260); }
    old_bomb[k] = blast;
  }
  // The hammer, and bombs of enemies.
  static uint8 old_hammer, old_foe[16];
  uint8 hammer = 0;
  for (int k = 0; k < 10; k++) hammer |= play && ancilla_type[k] == 0x16 && (link_item_in_hand & 2);
  if (hammer && !old_hammer) shake = shake > 1.5f ? shake : 1.5f, Rumble(0.6f, 120);
  old_hammer = hammer;
  for (int k = 0; k < 16; k++) {
    const uint8 blast = play && sprite_state[k] == 9 && sprite_type[k] == 0x4a && sprite_C[k] == 2;
    if (blast && !old_foe[k]) shake = shake > 2.2f ? shake : 2.2f, Rumble(0.7f, 220);
    old_foe[k] = blast;
  }
  // The fire medallion: everything bursts at once, and then one explosion follows the other.
  static int old_blast[16], old_phase;
  int spell = 9;
  while (spell >= 0 && ancilla_type[spell] != 0x19) spell--;
  const int phase = play && spell >= 0 ? bombos_var4 + 1 : 0;
  for (int i = 0; i < 16; i++) {
    const int blast = phase == 3 && i <= ancilla_step[spell] && bombos_arr3[i] >= 1 && bombos_arr3[i] < 8;
    if (blast && !old_blast[i]) shake = shake > 1.9f ? shake : 1.9f, Rumble(0.6f, 140);
    old_blast[i] = blast;
  }
  if (phase == 3 && old_phase != 3) shake = 4.5f, Rumble(1, 500);
  old_phase = phase;
  const int hurt = play && link_auxiliary_state == 1 && link_incapacitated_timer;
  if (hurt && !old_hurt) shake = shake > 1.2f ? shake : 1.2f, Rumble(0.6f, 180);
  old_hurt = hurt;
  if (play && (bg1_x_offset || bg1_y_offset)) Rumble(0.35f, 100);  // the ground shakes

  noise = noise * 1664525 + 1013904223;
  const float side = (noise >> 16 & 1) ? 1.0f : -1.0f;
  const bool on = g_hd2d_prefs.camera != 0;
  d->shake = on && shake > 0.15f ? shake * side : 0;
  const float closer = sees > d->dying ? sees : d->dying;
  d->pull = on ? closer : 0;
  d->zoom = on ? 1 + 0.30f * sees * (1 - d->dying) + 0.38f * d->dying + 0.025f * punch : 1;
}
