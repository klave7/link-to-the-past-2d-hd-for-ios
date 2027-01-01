#pragma once
namespace hd2d {
void ShowNotice(bool on);         // 3D on or off
void ShowEffectNotice(bool on);   // what is in the air on or off
void ShowFilterNotice(bool on);   // picture effects on or off
// 6 x 7 pixels for every letter. [ \\ ] are the letters with dots.
void Text(unsigned *pixels, int width, int x, int y, const char *text, unsigned ink);
}
