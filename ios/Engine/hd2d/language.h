#pragma once
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// The texts of the game in other languages. They come from a ROM in that language, which the player drops onto the window, and are
// kept in zelda3_language_<code>.dat. Languages have fixed numbers, 0 is the ROM of the USA.
enum { kLanguage_None = -1, kLanguage_Unreadable = -2, kLanguage_Usa = 0, kLanguage_Count = 11 };
int Hd2dLanguage_OfRom(const char *path);       // which ROM is this? Or one of the two above
const char *Hd2dLanguage_Name(int language);
void Hd2dLanguage_File(int language, char *to, size_t size);
bool Hd2dLanguage_Has(int language);            // its texts are there
bool Hd2dLanguage_Others(void);                 // there is something to choose from
int Hd2dLanguage_Now(void);
void Hd2dLanguage_Choose(int language);         // from the next text on
void Hd2dLanguage_Step(int by);                 // the next one that is there
void Hd2dLanguage_Start(void);                  // after the assets have been loaded
void Hd2dLanguage_Drop(const char *path);       // a file was dropped onto the window of the game
void Hd2dLanguage_Frame(void);
#ifdef __cplusplus
}
#endif
