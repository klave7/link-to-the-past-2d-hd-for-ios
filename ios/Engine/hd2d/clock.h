#pragma once
namespace hd2d {
struct DayLight {
  float tint[3], colour;   // every colour is multiplied by it, and how colourful the land still is
  float from[3], shadow;   // where the sun or the moon stands, and how strong its shadows are
  float evening;           // 1: lanterns and windows shine
};
DayLight ClockRun(float dt, bool story_night);
bool ClockOn();
void ClockSet(bool on);
void ClockSkip(float hours);
float ClockHour();
}
