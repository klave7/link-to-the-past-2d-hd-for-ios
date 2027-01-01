#pragma once
#include "src/types.h"
// How a place sounds: effects echo in caves and palaces, wind on the mountain, birds in the woods, crickets at night.
// Everything is made here out of noise and tones, there are no recordings.
void Hd2dSound_Frame(void);   // after every frame of the game
// `effects`: only the effects of the game, 534 samples of them, for the echo.
void Hd2dSound_Mix(int16 *out, int samples, int freq, const int16 *effects);
