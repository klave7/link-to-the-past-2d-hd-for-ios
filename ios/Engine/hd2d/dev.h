#ifndef HD2D_DEV_H_
#define HD2D_DEV_H_
#include "src/types.h"
void Hd2dDev_WritePpm(const char *name, const uint32 *px, int w, int h);
// Prints speed and drawing time once per second. Call once per game step.
void Hd2dDev_Stats(double draw_ms, bool drawn);
// Presses keys in the running game, for tests: "h:80 wait:500 Right:900" (key name:milliseconds)
void Hd2dDev_PressKeys(const char *script);
int Hd2dDev_Main(int argc, char **argv);
#endif
