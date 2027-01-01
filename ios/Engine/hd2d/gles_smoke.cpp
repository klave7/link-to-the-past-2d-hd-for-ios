#ifdef __ANDROID__
#include <SDL.h>
#include <GLES3/gl32.h>
#include <android/log.h>
#include <string>
#include <cmath>
#include "hd2d/gles_shader_source.h"
#define HD2D_FILTERS_CODE
#include "hd2d/filters.h"
#include "hd2d/shaders.h"
#define HD2D_SHADER_TEST_ONLY
#include "hd2d/effects.h"
#include "hd2d/stage_draw.h"
#undef HD2D_SHADER_TEST_ONLY
#include "hd2d/gles_visibility.h"
namespace {
using namespace hd2d;
constexpr char kTag[]="HD2D_GLES_TEST";
bool es32=false;
std::string TestSource(const char *s) {
  std::string src=ShaderSourceForApi(s,true);
  // A 3.1 desktop emulator can validate the shared shader math, but not prove
  // the production renderer's 3.2 device compatibility.
  if(!es32 && src.rfind("#version 320 es",0)==0)src.replace(0,15,"#version 310 es");
  return src;
}
GLuint Compile(GLenum t,const std::string &src){
 GLuint s=glCreateShader(t);const char *p=src.c_str();glShaderSource(s,1,&p,nullptr);glCompileShader(s);
 GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
 if(!ok){char log[4096]={};glGetShaderInfoLog(s,sizeof(log),nullptr,log);__android_log_print(ANDROID_LOG_ERROR,kTag,"%s",log);glDeleteShader(s);return 0;}
 return s;
}
GLuint Link(const char *name,const char *vs,const char *fs){
 auto v=Compile(GL_VERTEX_SHADER,TestSource(vs)),f=Compile(GL_FRAGMENT_SHADER,TestSource(fs));
 if(!v||!f){__android_log_print(ANDROID_LOG_ERROR,kTag,"FAIL shader %s",name);return 0;}
 GLuint p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);glDeleteShader(v);glDeleteShader(f);
 GLint ok=0;glGetProgramiv(p,GL_LINK_STATUS,&ok);
 if(!ok){char log[4096]={};glGetProgramInfoLog(p,sizeof(log),nullptr,log);__android_log_print(ANDROID_LOG_ERROR,kTag,"FAIL link %s: %s",name,log);glDeleteProgram(p);return 0;}
 __android_log_print(ANDROID_LOG_INFO,kTag,"PASS shader %s",name);return p;
}
bool ShaderTests(){
 struct Pair{const char *name,*vs,*fs;};
 const Pair pairs[]={
  {"shadow",kShadowVs,kShadowFs},{"scene",kSceneVs,kSceneFs},{"far-sky",kScreenVs,kFarSkyFs},
  {"smoke",kScreenVs,kSmokeFs},{"mirror",kScreenVs,kMirrorFs},{"mirror-soft",kScreenVs,kMirrorSoftFs},
  {"mirror-mix",kScreenVs,kMirrorMixFs},{"ao",kScreenVs,kAoFs},{"blur",kScreenVs,kBlurFs},
  {"bright",kScreenVs,kBrightFs},{"dof",kScreenVs,kDofFs},{"warp",kScreenVs,kWarpFs},{"final",kScreenVs,kFinalFs},
  {"cloak",kCloakVs,kCloakFs},{"shade",kShadeVs,kShadeFs},{"rain",kRainVs,kRainFs},{"mote",kMoteVs,kMoteFs},
  {"flat",kScreenVs,kFlatFs},{"tv",kScreenVs,kTvFs},{"spread",kScreenVs,kSpreadFs},{"beam",kScreenVs,kBeamFs},{"tube",kScreenVs,kTubeFs},
  {"sheet",kSheetVs,kSheetFs},{"fine",kFineVs,kFineFs},{"relief",kReliefVs,kReliefFs},{"gold",kGoldVs,kGoldFs},{"layer",kScreenVs,kLayerFs},{"spark",kGoldVs,kSparkFs},
  {"copy",kScreenVs,"#version 330 core\nin vec2 uv; layout(location=0) out vec4 o; uniform sampler2D uTex; void main(){o=vec4(texture(uTex,uv).rgb,0);}"}
 };
 bool good=true;for(auto &x:pairs){GLuint p=Link(x.name,x.vs,x.fs);if(p)glDeleteProgram(p);else good=false;}return good;
}
// Exercise the exact scene/aux formats, float copy used by cloak, and
// independent attachment state. This isn't a reconstruction of game art.
bool FloatTargetsTest(){
  GLuint fbo[2],tex[3],vao;
  glGenFramebuffers(2,fbo);glGenTextures(3,tex);glGenVertexArrays(1,&vao);
  auto create=[&](GLuint t,GLint internal,GLenum format){
    glBindTexture(GL_TEXTURE_2D,t);glTexImage2D(GL_TEXTURE_2D,0,internal,4,4,0,format,GL_FLOAT,nullptr);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
  };
  create(tex[0],GL_RGBA16F,GL_RGBA);create(tex[1],GL_RG32F,GL_RG);create(tex[2],GL_RGBA16F,GL_RGBA);
  glBindFramebuffer(GL_FRAMEBUFFER,fbo[0]);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex[0],0);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT1,GL_TEXTURE_2D,tex[1],0);
  const GLenum both[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1},one[]={GL_COLOR_ATTACHMENT0};
  glDrawBuffers(2,both);
  const GLenum sourceStatus=glCheckFramebufferStatus(GL_FRAMEBUFFER);
  glBindFramebuffer(GL_FRAMEBUFFER,fbo[1]);
  glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex[2],0);glDrawBuffers(1,one);
  const GLenum destStatus=glCheckFramebufferStatus(GL_FRAMEBUFFER);
  if(sourceStatus!=GL_FRAMEBUFFER_COMPLETE||destStatus!=GL_FRAMEBUFFER_COMPLETE){
    __android_log_print(ANDROID_LOG_ERROR,kTag,"FAIL float target FBO: %x/%x",sourceStatus,destStatus);return false;
  }
  glBindFramebuffer(GL_FRAMEBUFFER,fbo[0]);glViewport(0,0,4,4);
  glDisable(GL_DEPTH_TEST);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);
  const GLfloat initial[]={0.125f,0.25f,0.5f,0.25f},aux[]={0.5f,0.75f,0,1};
  glClearBufferfv(GL_COLOR,0,initial);glClearBufferfv(GL_COLOR,1,aux);
  auto read=[&](GLenum attachment,GLfloat *pixel){
    glReadBuffer(attachment);GLint fmt=0,typ=0;
    glGetIntegerv(GL_IMPLEMENTATION_COLOR_READ_FORMAT,&fmt);glGetIntegerv(GL_IMPLEMENTATION_COLOR_READ_TYPE,&typ);
    if((fmt!=GL_RGBA&&fmt!=GL_RG)||typ!=GL_FLOAT){
      // EXT_color_buffer_float also permits RGBA/FLOAT for floating-point FBOs.
      fmt=GL_RGBA;typ=GL_FLOAT;
    }
    glReadPixels(2,2,1,1,fmt,typ,pixel);
  };
  auto same=[](const GLfloat*p,const GLfloat*q,int n){for(int i=0;i<n;i++)if(std::fabs(p[i]-q[i])>0.0001f)return false;return true;};
  GLfloat before[4]={},auxBefore[4]={};read(GL_COLOR_ATTACHMENT0,before);read(GL_COLOR_ATTACHMENT1,auxBefore);
  bool good=same(before,initial,4)&&same(auxBefore,aux,2);
  const char *vs="#version 310 es\nprecision highp float;void main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)*4.0-1.0;gl_Position=vec4(p,0,1);}";
  const char *fs="#version 310 es\nprecision highp float;layout(location=0) out vec4 c;layout(location=1) out vec2 a;void main(){c=vec4(0.25,0.5,0.125,1.0);a=vec2(0.75,0.125);}";
  GLuint program=Link("float-mrt",vs,fs); if(!program)return false;
  glBindVertexArray(vao);glUseProgram(program);
  const GLfloat replacement[]={0.25f,0.5f,0.125f,1},auxReplacement[]={0.75f,0.125f};
  if(es32){
    glColorMaski(1,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glEnablei(GL_BLEND,0);glDisablei(GL_BLEND,1);
    glBlendEquationi(0,GL_FUNC_ADD);glBlendFunci(0,GL_ONE,GL_ONE);glDrawArrays(GL_TRIANGLES,0,3);
    GLfloat c[4]={},a[4]={};read(GL_COLOR_ATTACHMENT0,c);read(GL_COLOR_ATTACHMENT1,a);
    const GLfloat added[]={0.375f,0.75f,0.625f,1.25f};
    const bool indexed=same(c,added,4)&&same(a,aux,2)&&glGetError()==GL_NO_ERROR;
    __android_log_print(indexed?ANDROID_LOG_INFO:ANDROID_LOG_ERROR,kTag,"%s indexed blend and attachment mask",indexed?"PASS":"FAIL");
    good=good&&indexed;glDisablei(GL_BLEND,0);glColorMaski(1,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
  }else __android_log_print(ANDROID_LOG_INFO,kTag,"SKIP indexed blend/mask: ES 3.2 required");
  glDrawArrays(GL_TRIANGLES,0,3);
  GLfloat c[4]={},a[4]={};read(GL_COLOR_ATTACHMENT0,c);read(GL_COLOR_ATTACHMENT1,a);
  good=good&&same(c,replacement,4)&&same(a,auxReplacement,2);
  glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo[0]);glReadBuffer(GL_COLOR_ATTACHMENT0);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo[1]);glDrawBuffers(1,one);
  glBlitFramebuffer(0,0,4,4,0,0,4,4,GL_COLOR_BUFFER_BIT,GL_NEAREST);
  glBindFramebuffer(GL_FRAMEBUFFER,fbo[1]);GLfloat copied[4]={};read(GL_COLOR_ATTACHMENT0,copied);
  const GLenum err=glGetError();good=good&&same(copied,replacement,4)&&err==GL_NO_ERROR;
  __android_log_print(good?ANDROID_LOG_INFO:ANDROID_LOG_ERROR,kTag,"%s RGBA16F/RG32F MRT and same-format float blit, GL error=%x",good?"PASS":"FAIL",err);
  glBindFramebuffer(GL_FRAMEBUFFER,0);glDeleteProgram(program);glDeleteVertexArrays(1,&vao);glDeleteFramebuffers(2,fbo);glDeleteTextures(3,tex);
  return good;
}
bool CountTest(){
 constexpr int w=7,h=5;GLuint fbo,color,depth,vao;
 glGenFramebuffers(1,&fbo);glGenTextures(1,&color);glGenTextures(1,&depth);glGenVertexArrays(1,&vao);
 glBindFramebuffer(GL_FRAMEBUFFER,fbo);
 glBindTexture(GL_TEXTURE_2D,color);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,w,h,0,GL_RGBA,GL_FLOAT,nullptr);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,color,0);
 glBindTexture(GL_TEXTURE_2D,depth);glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH24_STENCIL8,w,h,0,GL_DEPTH_STENCIL,GL_UNSIGNED_INT_24_8,nullptr);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,depth,0);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){__android_log_print(ANDROID_LOG_ERROR,kTag,"FAIL count source framebuffer");return false;}
 glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glViewport(0,0,w,h);glClearDepthf(0.5f);glClear(GL_DEPTH_BUFFER_BIT);
 const char *vs=R"(#version 310 es
precision highp float;
uniform float uZ;
void main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1)*4.0-1.0;gl_Position=vec4(p,uZ,1.0);}
)";
 const char *fs=R"(#version 310 es
precision highp float;
layout(location=0) out vec4 o;
void main(){if(gl_FragCoord.x<1.0)discard;o=vec4(1,0,0,0);}
)";
 GLuint p=Link("synthetic-count",vs,fs);if(!p)return false;
 GlesVisibilityCounter count;glDepthMask(GL_FALSE);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);
 glEnable(GL_BLEND);glBlendEquation(GL_FUNC_ADD);glBlendFunc(GL_ONE,GL_ONE);glBindVertexArray(vao);
 count.Prepare(depth,w,h);
 for(unsigned k=0;k<2;k++){
  count.BeginPass();glUseProgram(p);glDepthFunc(k?GL_GREATER:GL_ALWAYS);
  for(float z:{-0.5f,0.5f}){glUniform1f(glGetUniformLocation(p,"uZ"),z);glDrawArrays(GL_TRIANGLES,0,3);}
  count.ReducePass(fbo,k);
 }
 count.Finish();GLuint all=0,below=0;bool ready=false;
 for(int i=0;i<200&&!ready;i++){ready=count.TryRead(all,below);if(!ready)SDL_Delay(10);}
 GLenum err=glGetError();bool ok=ready&&all==60&&below==30&&err==GL_NO_ERROR;
 __android_log_print(ok?ANDROID_LOG_INFO:ANDROID_LOG_ERROR,kTag,"%s count: all=%u expected=60, hidden=%u expected=30, GL error=%x",ok?"PASS":"FAIL",all,below,err);return ok;
}
}
extern "C" __attribute__((visibility("default"))) int Hd2dGlesSmokeMain(int,char**){
 if(SDL_Init(SDL_INIT_VIDEO)!=0){__android_log_print(ANDROID_LOG_ERROR,kTag,"SDL init: %s",SDL_GetError());return 1;}
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
 auto *window=SDL_CreateWindow("HD2D synthetic validation",0,0,800,450,SDL_WINDOW_OPENGL);
 if(!window){__android_log_print(ANDROID_LOG_ERROR,kTag,"Window: %s",SDL_GetError());return 1;}
 auto ctx=SDL_GL_CreateContext(window);
 if(!ctx){SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);ctx=SDL_GL_CreateContext(window);}
 if(!ctx){__android_log_print(ANDROID_LOG_ERROR,kTag,"Context: %s",SDL_GetError());return 1;}
 GLint major=0,minor=0;glGetIntegerv(GL_MAJOR_VERSION,&major);glGetIntegerv(GL_MINOR_VERSION,&minor);
 es32=major>3||(major==3&&minor>=2);
 __android_log_print(ANDROID_LOG_INFO,kTag,"GL=%s, renderer=%s; 3.2=%d",glGetString(GL_VERSION),glGetString(GL_RENDERER),es32);
 const bool floatColor=SDL_GL_ExtensionSupported("GL_EXT_color_buffer_float"),floatBlend=SDL_GL_ExtensionSupported("GL_EXT_float_blend");
 __android_log_print(ANDROID_LOG_INFO,kTag,"Extensions: color_buffer_float=%d float_blend=%d",floatColor,floatBlend);
 bool shaders=ShaderTests();bool targets=FloatTargetsTest();bool counts=CountTest();
 bool pass=shaders&&targets&&counts&&(!es32||(floatColor&&floatBlend));
 __android_log_print(pass?ANDROID_LOG_INFO:ANDROID_LOG_ERROR,kTag,"RESULT %s (%s)",pass?"PASS":"FAIL",es32?"GLES 3.2":"GLES 3.1 subset");
 SDL_GL_DeleteContext(ctx);SDL_DestroyWindow(window);SDL_Quit();return pass?0:1;
}
#endif
