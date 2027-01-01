// ANGLE (EGL on Metal) glue that replaces SDL's GL context functions on iOS.
#include <SDL.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

#undef SDL_GL_CreateContext
static EGLDisplay g_dpy;
static EGLSurface g_surf;
static EGLContext g_ctx;
static void *g_layer;
void ios_SetMetalLayer(void *l) { g_layer = l; }

SDL_GLContext ios_GL_CreateContext(SDL_Window *w) {
  void *layer = g_layer;
  if (!layer) { SDL_SetError("no CAMetalLayer"); return NULL; }
  const EGLint dattr[] = { EGL_PLATFORM_ANGLE_TYPE_ANGLE, EGL_PLATFORM_ANGLE_TYPE_METAL_ANGLE, EGL_NONE };
  PFNEGLGETPLATFORMDISPLAYEXTPROC getpd = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
  g_dpy = getpd ? getpd(EGL_PLATFORM_ANGLE_ANGLE, EGL_DEFAULT_DISPLAY, dattr) : eglGetDisplay(EGL_DEFAULT_DISPLAY);
  EGLint maj, min;
  if (!eglInitialize(g_dpy, &maj, &min)) { SDL_SetError("eglInitialize failed 0x%x", eglGetError()); return NULL; }
  const EGLint cattr[] = { EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
    EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE };
  EGLConfig cfg; EGLint n = 0;
  if (!eglChooseConfig(g_dpy, cattr, &cfg, 1, &n) || n < 1) { SDL_SetError("no EGL config"); return NULL; }
  g_surf = eglCreateWindowSurface(g_dpy, cfg, (EGLNativeWindowType)layer, NULL);
  if (g_surf == EGL_NO_SURFACE) { SDL_SetError("eglCreateWindowSurface 0x%x", eglGetError()); return NULL; }
  const EGLint xattr[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE };
  g_ctx = eglCreateContext(g_dpy, cfg, EGL_NO_CONTEXT, xattr);
  if (g_ctx == EGL_NO_CONTEXT) { SDL_SetError("eglCreateContext 0x%x", eglGetError()); return NULL; }
  eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx);
  fprintf(stderr, "ANGLE EGL %d.%d, GL_RENDERER=%s GL_VERSION=%s\n", maj, min, glGetString(GL_RENDERER), glGetString(GL_VERSION));
  return (SDL_GLContext)g_ctx;
}
void ios_GL_DeleteContext(SDL_GLContext c) { eglMakeCurrent(g_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); eglDestroyContext(g_dpy, g_ctx); eglDestroySurface(g_dpy, g_surf); }
int ios_GL_MakeCurrent(SDL_Window *w, SDL_GLContext c) { return eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx) ? 0 : -1; }
SDL_GLContext ios_GL_GetCurrentContext(void) { return (SDL_GLContext)eglGetCurrentContext(); }
void ios_GL_SwapWindow(SDL_Window *w) { eglSwapBuffers(g_dpy, g_surf); }
int ios_GL_SetSwapInterval(int i) { return eglSwapInterval(g_dpy, i) ? 0 : -1; }
void ios_GL_GetDrawableSize(SDL_Window *w, int *wd, int *ht) {
  EGLint a = 0, b = 0; eglQuerySurface(g_dpy, g_surf, EGL_WIDTH, &a); eglQuerySurface(g_dpy, g_surf, EGL_HEIGHT, &b);
  if (wd) *wd = a; if (ht) *ht = b;
}
void *ios_GL_GetProcAddress(const char *p) { return (void *)eglGetProcAddress(p); }
SDL_bool ios_GL_ExtensionSupported(const char *e) {
  const char *x = (const char *)glGetString(GL_EXTENSIONS);
  if (!x) return SDL_FALSE;
  size_t l = strlen(e);
  for (const char *p = x; (p = strstr(p, e)); p += l)
    if ((p == x || p[-1] == ' ') && (p[l] == ' ' || p[l] == 0)) return SDL_TRUE;
  return SDL_FALSE;
}
int ios_GL_SetAttribute(SDL_GLattr a, int v) { return 0; }
int ios_GL_GetAttribute(SDL_GLattr a, int *v) {
  if (a == SDL_GL_CONTEXT_MAJOR_VERSION) *v = 3; else if (a == SDL_GL_CONTEXT_MINOR_VERSION) *v = 0; else *v = 0; return 0;
}
// Games data lives in the app's Documents folder (files app / ROM import target).
const char *SDL_AndroidGetExternalStoragePath(void) {
  static char path[1024];
  if (!path[0]) {
    char *base = SDL_GetPrefPath("ZeldaHD2D", "Game");
    if (!base) return NULL;
    strncpy(path, base, sizeof(path) - 1); SDL_free(base);
    size_t n = strlen(path); if (n && path[n - 1] == '/') path[n - 1] = 0;
  }
  return path;
}

// Called once before zelda_main(): we own the app entry point, not SDL.
void ios_PrepareSDL(void) { SDL_SetMainReady(); }

// Touch controls -> engine: synthesize the default KeyMap keys (zelda3.ini [KeyMap] Controls).
// cmd order: Up, Down, Left, Right, Select, Start, A, B, X, Y, L, R
void ios_PushPad(int cmd, int down) {
  static const SDL_Keycode keys[12] = { SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_RSHIFT, SDLK_RETURN,
                                        SDLK_x, SDLK_z, SDLK_s, SDLK_a, SDLK_c, SDLK_v };
  if (cmd < 0 || cmd >= 12) return;
  SDL_Event e; SDL_zero(e);
  e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
  e.key.keysym.sym = keys[cmd];
  e.key.keysym.scancode = SDL_GetScancodeFromKey(keys[cmd]);
  SDL_PushEvent(&e);
}
