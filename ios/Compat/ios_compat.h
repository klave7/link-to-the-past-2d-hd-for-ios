// Force-included into every engine translation unit on iOS.
// The engine's Android GLES path is reused (__ANDROID__ is defined for the engine
// target); this header supplies the pieces that Android's SDL fork provided.
#pragma once
#define HD2D_IOS 1
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED 1
#endif
#define main zelda_main
#ifdef __OBJC__
#else
#include <SDL.h>
#endif
#ifdef __cplusplus
extern "C" {
#endif
const char *SDL_AndroidGetExternalStoragePath(void);
void ios_SetMetalLayer(void *caMetalLayer);
SDL_GLContext ios_GL_CreateContext(SDL_Window *w);
void ios_GL_DeleteContext(SDL_GLContext c);
int ios_GL_MakeCurrent(SDL_Window *w, SDL_GLContext c);
SDL_GLContext ios_GL_GetCurrentContext(void);
void ios_GL_SwapWindow(SDL_Window *w);
int ios_GL_SetSwapInterval(int i);
void ios_GL_GetDrawableSize(SDL_Window *w, int *wd, int *ht);
void *ios_GL_GetProcAddress(const char *p);
SDL_bool ios_GL_ExtensionSupported(const char *e);
int ios_GL_SetAttribute(SDL_GLattr a, int v);
int ios_GL_GetAttribute(SDL_GLattr a, int *v);
#ifdef __cplusplus
}
#endif
#define SDL_GL_CreateContext ios_GL_CreateContext
#define SDL_GL_DeleteContext ios_GL_DeleteContext
#define SDL_GL_MakeCurrent ios_GL_MakeCurrent
#define SDL_GL_GetCurrentContext ios_GL_GetCurrentContext
#define SDL_GL_SwapWindow ios_GL_SwapWindow
#define SDL_GL_SetSwapInterval ios_GL_SetSwapInterval
#define SDL_GL_GetDrawableSize ios_GL_GetDrawableSize
#define SDL_GL_GetProcAddress ios_GL_GetProcAddress
#define SDL_GL_ExtensionSupported ios_GL_ExtensionSupported
#define SDL_GL_SetAttribute ios_GL_SetAttribute
#define SDL_GL_GetAttribute ios_GL_GetAttribute
#define SDL_WINDOW_OPENGL 0
