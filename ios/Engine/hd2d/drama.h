#pragma once
#include "src/types.h"
#ifdef __cplusplus
extern "C" {
#endif
// What the player should feel: the view of a boss when he appears, the weight of hits, explosions, his end.
typedef struct Hd2dDrama {
  float zoom, pull;     // 1: no closer than usual; how far the picture moves towards the boss, 0 to 1
  float x, y;           // where he is on the map
  float shake;          // in pixels of the game
  float dying, flash;   // he falls apart, and the flash at the end, 0 to 1
  float burst;          // seconds since then, < 0: none
} Hd2dDrama;
extern Hd2dDrama g_hd2d_drama;
void Hd2dDrama_Frame(void);        // after every frame of the game
float Hd2dDrama_Rumble(int *ms);   // 0: nothing new, else how strong the controller should shake

#ifdef __cplusplus
}
#endif
