#pragma once
#ifdef HD2D_IOS
#include "hd2d/gles_visibility_ios.h"
#else
// GLES does not support desktop GL_SAMPLES_PASSED. Render the same fragments
// and depth comparisons to an independent single-sample half-float count
// target, then reduce the counts on GPU and read the two totals asynchronously.
// Never replace the original ratio with a boolean occlusion query.
#include <GLES3/gl32.h>
#include <cstdio>
#include <cstdlib>
#include "hd2d/gles_visibility_shader.h"
namespace hd2d {
class GlesVisibilityCounter {
 public:
  void Prepare(GLuint depth, int width, int height) {
    if (!program_) Init();
    if (fence_) Fail("visibility request still pending");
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
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,texture_,0);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_TEXTURE_2D,depth,0);
    const GLenum attachment=GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1,&attachment);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
      Fail("visibility framebuffer incomplete");
    const GLuint zero[2]={0,0};
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffer_);
    glBufferData(GL_SHADER_STORAGE_BUFFER,sizeof(zero),zero,GL_DYNAMIC_READ);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,buffer_);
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
    // Avoid attachment feedback by unbinding the count FBO before sampling.
    glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo);
    glMemoryBarrier(GL_FRAMEBUFFER_BARRIER_BIT|GL_TEXTURE_FETCH_BARRIER_BIT);
    glUseProgram(program_);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture_);
    glUniform1i(glGetUniformLocation(program_,"uCountTex"),0);
    glUniform1ui(glGetUniformLocation(program_,"uIndex"),index);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,buffer_);
    glDispatchCompute((width_+15)/16,(height_+15)/16,1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
  }
  void Finish() {
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_BUFFER_UPDATE_BARRIER_BIT);
    fence_=glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE,0);
    if(!fence_) Fail("visibility fence creation failed");
  }
  bool TryRead(GLuint &all,GLuint &below) {
    if(!fence_)return false;
    GLenum r=glClientWaitSync(fence_,GL_SYNC_FLUSH_COMMANDS_BIT,0);
    if(r==GL_TIMEOUT_EXPIRED)return false;
    if(r!=GL_ALREADY_SIGNALED && r!=GL_CONDITION_SATISFIED)Fail("visibility fence failed");
    glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffer_);
    const GLuint *v=static_cast<const GLuint*>(glMapBufferRange(GL_SHADER_STORAGE_BUFFER,0,2*sizeof(GLuint),GL_MAP_READ_BIT));
    if(!v)Fail("visibility readback failed");
    all=v[0];below=v[1];
    if(!glUnmapBuffer(GL_SHADER_STORAGE_BUFFER))Fail("visibility readback corrupt");
    glDeleteSync(fence_);fence_=nullptr;
    return true;
  }
 private:
  static void Fail(const char *message) { std::fprintf(stderr,"hd2d GLES: %s\n",message);std::exit(1); }
  void Init() {
    GLuint s=glCreateShader(GL_COMPUTE_SHADER);const char *source=kVisibilityReduceCs;
    glShaderSource(s,1,&source,nullptr);glCompileShader(s);
    GLint ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char log[2048]={};glGetShaderInfoLog(s,sizeof(log),nullptr,log);Fail(log);}
    program_=glCreateProgram();glAttachShader(program_,s);glLinkProgram(program_);glDeleteShader(s);
    glGetProgramiv(program_,GL_LINK_STATUS,&ok);
    if(!ok){char log[2048]={};glGetProgramInfoLog(program_,sizeof(log),nullptr,log);Fail(log);}
    glGenBuffers(1,&buffer_);
  }
  GLuint fbo_=0,texture_=0,buffer_=0,program_=0;
  GLsync fence_=nullptr;
  int width_=0,height_=0;
};
} // namespace hd2d
#endif  // HD2D_IOS
