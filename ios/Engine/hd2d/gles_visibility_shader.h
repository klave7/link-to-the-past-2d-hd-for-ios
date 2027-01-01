#pragma once
namespace hd2d {
static const char kVisibilityReduceCs[] = R"(#version 310 es
precision highp float;
precision highp int;
precision highp sampler2D;
layout(local_size_x=16, local_size_y=16) in;
uniform sampler2D uCountTex;
uniform uint uIndex;
layout(std430, binding=0) buffer VisibilityResult { uint totals[2]; };
shared uint tile[256];
void main() {
  ivec2 p=ivec2(gl_GlobalInvocationID.xy);
  ivec2 size=textureSize(uCountTex,0);
  uint index=gl_LocalInvocationIndex;
  tile[index]=all(lessThan(p,size)) ? uint(round(texelFetch(uCountTex,p,0).r)) : 0u;
  barrier();
  for(uint stride=128u;stride>0u;stride>>=1u) {
    if(index<stride) tile[index]+=tile[index+stride];
    barrier();
  }
  if(index==0u) atomicAdd(totals[uIndex],tile[0]);
}
)";
} // namespace hd2d
