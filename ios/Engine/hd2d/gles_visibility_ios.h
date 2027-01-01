#pragma once
// ES 3.0 (ANGLE/Metal) version of GlesVisibilityCounter: no compute shaders or SSBOs.
// Same contract as the ES 3.2 version: render the fragments to a half-float count
// target, reduce the counts on the GPU, read the two totals back asynchronously.
// Reduction: a fragment pass sums each 16x16 block of counts into an R32F texel (every
// block sum is an exact float: <= 256*2048); the small result is read back through a
// pixel-pack buffer behind a fence and added exactly on the CPU.
#include <GLES3/gl32.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
namespace hd2d {
class GlesVisibilityCounter {
 public:
  void Prepare(GLuint depth, int width, int height) {
    if (!program_) Init();
    if (pending_) Fail("visibility request still pending");
    if (!fbo_) glGenFramebuffers(1,&fbo_),glGenTextures(1,&texture_);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo_);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture_);
    if(width!=width_ || height!=height_) {
      width_=width; height_=height;
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
      glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
      rw_=(width+15)/16; rh_=(height+15)/16;
      for (int i=0;i<2;i++) {
        if(!rtex_[i]) glGenTextures(1,&rtex_[i]);
        glBindTexture(GL_TEXTURE_2D,rtex_[i]);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R32F,rw_,rh_,0,GL_RED,GL_FLOAT,nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo_[i]);
        glBufferData(GL_PIXEL_PACK_BUFFER,(GLsizeiptr)rw_*rh_*sizeof(float),nullptr,GL_STREAM_READ);
      }
      glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
      glBindTexture(GL_TEXTURE_2D,texture_);
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture_,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,depth,0);
    const GLenum attachment=GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1,&attachment);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
      Fail("visibility framebuffer incomplete");
  }
  void BeginPass() {
    glBindFramebuffer(GL_FRAMEBUFFER,fbo_);glViewport(0,0,width_,height_);
    const bool scissor=glIsEnabled(GL_SCISSOR_TEST);
    if(scissor) glDisable(GL_SCISSOR_TEST);
    const GLfloat zero[4]={};
    glClearBufferfv(GL_COLOR,0,zero);
    if(scissor) glEnable(GL_SCISSOR_TEST);
  }
  void ReducePass(GLuint scene_fbo,unsigned index) {
    GLint vp[4],vao=0,prog=0;GLboolean cm[4];
    glGetIntegerv(GL_VIEWPORT,vp);glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);glGetIntegerv(GL_CURRENT_PROGRAM,&prog);
    glGetBooleanv(GL_COLOR_WRITEMASK,cm);
    const GLboolean depth=glIsEnabled(GL_DEPTH_TEST),blend=glIsEnabled(GL_BLEND),stencil=glIsEnabled(GL_STENCIL_TEST),scissor=glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_STENCIL_TEST);glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
    if(!rfbo_) glGenFramebuffers(1,&rfbo_);
    glBindFramebuffer(GL_FRAMEBUFFER,rfbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,rtex_[index],0);
    const GLenum attachment=GL_COLOR_ATTACHMENT0;glDrawBuffers(1,&attachment);
    glViewport(0,0,rw_,rh_);
    glUseProgram(program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture_);
    glUniform1i(glGetUniformLocation(program_,"uCountTex"),0);
    glBindVertexArray(vao_);glDrawArrays(GL_TRIANGLES,0,3);
    glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo);
    glViewport(vp[0],vp[1],vp[2],vp[3]);glBindVertexArray(vao);glUseProgram(prog);
    glColorMask(cm[0],cm[1],cm[2],cm[3]);
    if(depth)glEnable(GL_DEPTH_TEST);if(blend)glEnable(GL_BLEND);if(stencil)glEnable(GL_STENCIL_TEST);if(scissor)glEnable(GL_SCISSOR_TEST);
  }
  void Finish() {
    GLint prevRead=0;glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&prevRead);
    for (int i=0;i<2;i++) {
      glBindFramebuffer(GL_READ_FRAMEBUFFER,rfbo_);
      glFramebufferTexture2D(GL_READ_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,rtex_[i],0);
      glReadBuffer(GL_COLOR_ATTACHMENT0);
      glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo_[i]);
      glPixelStorei(GL_PACK_ALIGNMENT,4);
      glReadPixels(0,0,rw_,rh_,GL_RED,GL_FLOAT,nullptr);
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,prevRead);
    fence_=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
    if(!fence_) Fail("visibility fence creation failed");
    pending_=true;
  }
  bool TryRead(GLuint &all,GLuint &below) {
    if(!pending_)return false;
    GLenum r=glClientWaitSync(fence_,GL_SYNC_FLUSH_COMMANDS_BIT,0);
    if(r==GL_TIMEOUT_EXPIRED)return false;
    if(r!=GL_ALREADY_SIGNALED && r!=GL_CONDITION_SATISFIED)Fail("visibility fence failed");
    uint64_t total[2]={0,0};
    const size_t bytes=(size_t)rw_*rh_*sizeof(float);
    for (int i=0;i<2;i++) {
      glBindBuffer(GL_PIXEL_PACK_BUFFER,pbo_[i]);
      const float *v=static_cast<const float*>(glMapBufferRange(GL_PIXEL_PACK_BUFFER,0,bytes,GL_MAP_READ_BIT));
      if(!v)Fail("visibility readback failed");
      for(size_t k=0;k<(size_t)rw_*rh_;k++) total[i]+=(uint64_t)(v[k]+0.5f);
      if(!glUnmapBuffer(GL_PIXEL_PACK_BUFFER))Fail("visibility readback corrupt");
    }
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    all=(GLuint)total[0];below=(GLuint)total[1];
    glDeleteSync(fence_);fence_=nullptr;pending_=false;
    return true;
  }
 private:
  static void Fail(const char *message) { std::fprintf(stderr,"hd2d GLES: %s\n",message);std::exit(1); }
  GLuint Compile(GLenum type,const char *src) {
    GLuint s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[2048]={};glGetShaderInfoLog(s,sizeof(log),nullptr,log);Fail(log);}
    return s;
  }
  void Init() {
    static const char vs[]="#version 300 es\nvoid main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); gl_Position=vec4(p*2.0-1.0,0.0,1.0); }\n";
    static const char fs[]=
      "#version 300 es\nprecision highp float;precision highp int;precision highp sampler2D;\n"
      "uniform sampler2D uCountTex;out float oSum;\n"
      "void main(){ivec2 base=ivec2(gl_FragCoord.xy)*16;ivec2 sz=textureSize(uCountTex,0);float s=0.0;\n"
      " for(int y=0;y<16;++y)for(int x=0;x<16;++x){ivec2 p=base+ivec2(x,y);if(p.x<sz.x&&p.y<sz.y)s+=round(texelFetch(uCountTex,p,0).r);}\n"
      " oSum=s;}\n";
    GLuint v=Compile(GL_VERTEX_SHADER,vs),f=Compile(GL_FRAGMENT_SHADER,fs);
    program_=glCreateProgram();glAttachShader(program_,v);glAttachShader(program_,f);glLinkProgram(program_);
    glDeleteShader(v);glDeleteShader(f);
    GLint ok=0;glGetProgramiv(program_,GL_LINK_STATUS,&ok);
    if(!ok){char log[2048]={};glGetProgramInfoLog(program_,sizeof(log),nullptr,log);Fail(log);}
    glGenVertexArrays(1,&vao_);glGenBuffers(2,pbo_);
  }
  GLuint fbo_=0,rfbo_=0,texture_=0,program_=0,vao_=0;
  GLuint rtex_[2]={0,0},pbo_[2]={0,0};
  GLsync fence_=nullptr;bool pending_=false;
  int width_=0,height_=0,rw_=0,rh_=0;
};
} // namespace hd2d
