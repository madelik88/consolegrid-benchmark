// Native Mac reference path. No x86 instructions or D3D dependencies.
#include "tiny_llm_quant.h"
#if defined(__aarch64__) && defined(__ARM_FEATURE_DOTPROD)
#include <arm_neon.h>
#endif
namespace cg { namespace tiny {
float simdDot(const float* a,const float* b,int n){
#if defined(__aarch64__) && defined(__ARM_FEATURE_DOTPROD)
    float32x4_t sum=vdupq_n_f32(0);int i=0;
    for(;i+4<=n;i+=4)sum=vfmaq_f32(sum,vld1q_f32(a+i),vld1q_f32(b+i));
    float result=vaddvq_f32(sum);for(;i<n;++i)result+=a[i]*b[i];return result;
#else
    return scalarDot(a,b,n);
#endif
}
int32_t packedSimd(const uint8_t* w,const int8_t* a,int n,int bits){return packedScalar(w,a,n,bits);}
float groupedDotSimd(const uint8_t* w,const int8_t* a,const float* xs,const float* ws,int n){
    float out=0;
    for(int k=0;k<n;k+=32){
#if defined(__aarch64__) && defined(__ARM_FEATURE_DOTPROD)
        auto packed=vld1q_u8(w+k/2);
        auto lo=vshrq_n_s8(vshlq_n_s8(vreinterpretq_s8_u8(packed),4),4);
        auto hi=vshrq_n_s8(vreinterpretq_s8_u8(packed),4);
        int32x4_t q=vdotq_s32(vdupq_n_s32(0),vzip1q_s8(lo,hi),vld1q_s8(a+k));
        q=vdotq_s32(q,vzip2q_s8(lo,hi),vld1q_s8(a+k+16));int32_t sum=vaddvq_s32(q);
#else
        int32_t sum=packedScalar(w+k/2,a+k,32,4);
#endif
        volatile float term=float(sum)*xs[k/32]*ws[k/32];out+=term;
    }
    return out;
}
}}
