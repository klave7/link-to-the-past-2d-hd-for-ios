#include <stdint.h>
int zelda_main(int argc, char **argv);
void ios_SetMetalLayer(void *caMetalLayer);
const char *SDL_AndroidGetExternalStoragePath(void);
void ios_PrepareSDL(void);
#include <stdbool.h>
void ios_PushPad(int cmd, int down);
int SS_GetLinkX(void); int SS_GetLinkY(void); int SS_GetArea(void); int SS_GetModule(void);
bool SS_IsIndoors(void); void SS_ReadSram(uint8_t *out, int n);
int SS_GetEquippedSlot(void); int SS_GetEquippedSlotX(void); int SS_GetDungeon(void);
void SS_EquipSlot(int slot); void SS_AssignSlotX(int slot);
bool SS_RenderIconSheet(uint32_t *px); bool SS_RenderWorldMap(uint32_t *px, bool dark);
bool SS_RenderLinkFace(uint32_t *px, int chunk);
void SS_SetHudHidden(bool hide);
bool SS_GetIndoorExit(int *out);
int ios_PythonExtract(const char *bundle, const unsigned char *rom, size_t len, const char *cacheDir, const char *outPath, char *err, size_t errLen);
bool SS_RenderGlyphSheet(uint32_t *px); bool SS_RenderLetterSheet(uint32_t *px);
void SS_ReadDungFlags(uint8_t *out, int n);
int SS_GetDungeonLayout(int palace, uint8_t *out, int cap);
bool SS_RenderDungeonFloor(int palace, int floorIdx, uint32_t *px);
bool SS_RenderMapIcons(int palace, uint32_t *px);
uint32_t SS_GetFeatures(void); void SS_SetFeature(unsigned mask, bool on);
void SS_SetWidescreen(bool on); bool SS_IsWidescreen(void);
