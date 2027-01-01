// iOS: ANGLE (Metal) exposes OpenGL ES 3.0 plus EXT_draw_buffers_indexed.
// Map the ES 3.2 indexed entry points to their EXT equivalents.
#pragma once
#ifndef GL_GLEXT_PROTOTYPES
#define GL_GLEXT_PROTOTYPES 1
#endif
#include_next <GLES3/gl32.h>
#include <GLES2/gl2ext.h>
#define glColorMaski glColorMaskiEXT
#define glEnablei glEnableiEXT
#define glDisablei glDisableiEXT
#define glIsEnabledi glIsEnablediEXT
#define glBlendFunci glBlendFunciEXT
#define glBlendEquationi glBlendEquationiEXT
#define glBlendFuncSeparatei glBlendFuncSeparateiEXT
#define glBlendEquationSeparatei glBlendEquationSeparateiEXT
