#include "quantized.h"
#include "tiny_llm_quant.h"
#include <immintrin.h>
#include <cstring>
namespace cg {
static __m256i unpack4(const uint8_t* p){
    __m128i x=_mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
    const __m128i mask=_mm_set1_epi8(15),offset=_mm_set1_epi8(8);
    auto lo=_mm_and_si128(x,mask),hi=_mm_and_si128(_mm_srli_epi16(x,4),mask);
    lo=_mm_sub_epi8(_mm_xor_si128(lo,offset),offset);hi=_mm_sub_epi8(_mm_xor_si128(hi,offset),offset);
    return _mm256_set_m128i(_mm_unpackhi_epi8(lo,hi),_mm_unpacklo_epi8(lo,hi));
}
int32_t quantDotAvx2(const Quantized& q,unsigned row){
    auto w=q.weights.data()+row*q.stride();unsigned k=0;
    __m256i sum=_mm256_setzero_si256();
    for(;k+32<=q.n;k+=32){
        auto a=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(q.x.data()+k));
        auto b=q.bits==8?_mm256_loadu_si256(reinterpret_cast<const __m256i*>(w+k)):unpack4(w+k/2);
        // abs(a) unsigned, sign(b,a) signed. Symmetric [-127,127] makes
        // each pair <= 32258, hence maddubs cannot saturate int16.
        auto pairs=_mm256_maddubs_epi16(_mm256_abs_epi8(a),_mm256_sign_epi8(b,a));
        sum=_mm256_add_epi32(sum,_mm256_madd_epi16(pairs,_mm256_set1_epi16(1)));
    }
    alignas(32) int32_t v[8];_mm256_store_si256(reinterpret_cast<__m256i*>(v),sum);
    int32_t s=0;for(int32_t z:v)s+=z;
    for(;k<q.n;++k){int b=q.bits==8?int(w[k]):int((w[k/2]>>((k&1)*4))&15);int half=q.bits==8?128:8;if(b>=half)b-=2*half;s+=b*int(q.x[k]);}
    _mm256_zeroupper();return s;
}
int32_t tiny::packedSimd(const uint8_t* w,const int8_t* input,int n,int bits){
    unsigned k=0;
    __m256i sum=_mm256_setzero_si256();
    for(;k+32<=unsigned(n);k+=32){
        auto a=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(input+k));
        auto b=bits==8?_mm256_loadu_si256(reinterpret_cast<const __m256i*>(w+k)):unpack4(w+k/2);
        // abs(a) unsigned, sign(b,a) signed. Symmetric [-127,127] makes
        // each pair <= 32258, hence maddubs cannot saturate int16.
        auto pairs=_mm256_maddubs_epi16(_mm256_abs_epi8(a),_mm256_sign_epi8(b,a));
        sum=_mm256_add_epi32(sum,_mm256_madd_epi16(pairs,_mm256_set1_epi16(1)));
    }
    alignas(32) int32_t v[8];_mm256_store_si256(reinterpret_cast<__m256i*>(v),sum);
    int32_t s=0;for(int32_t z:v)s+=z;
    for(;k<unsigned(n);++k){int b=bits==8?int(w[k]):int((w[k/2]>>((k&1)*4))&15);int half=bits==8?128:8;if(b>=half)b-=2*half;s+=b*int(input[k]);}
    _mm256_zeroupper();return s;
}
float tiny::groupedDotSimd(const uint8_t* w,const int8_t* x,const float* aScale,const float* wScale,int n){
    float sum=0;
    for(int k=0;k<n;k+=32){
        auto a=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(x+k));
        auto b=unpack4(w+k/2);
        auto pairs=_mm256_maddubs_epi16(_mm256_abs_epi8(a),_mm256_sign_epi8(b,a));
        auto q=_mm256_madd_epi16(pairs,_mm256_set1_epi16(1));
        auto r=_mm_add_epi32(_mm256_castsi256_si128(q),_mm256_extracti128_si256(q,1));
        r=_mm_hadd_epi32(r,r);r=_mm_hadd_epi32(r,r);
        volatile float product=float(_mm_cvtsi128_si32(r))*aScale[k/32]*wScale[k/32];
        sum+=product;
    }
    _mm256_zeroupper();return sum;
}
float floatDotAvx2(const float* w,const float* x,unsigned n){
    __m256 a=_mm256_setzero_ps(),b=a,c=a,d=a;unsigned k=0;
    for(;k+32<=n;k+=32){
        a=_mm256_fmadd_ps(_mm256_loadu_ps(w+k),_mm256_loadu_ps(x+k),a);
        b=_mm256_fmadd_ps(_mm256_loadu_ps(w+k+8),_mm256_loadu_ps(x+k+8),b);
        c=_mm256_fmadd_ps(_mm256_loadu_ps(w+k+16),_mm256_loadu_ps(x+k+16),c);
        d=_mm256_fmadd_ps(_mm256_loadu_ps(w+k+24),_mm256_loadu_ps(x+k+24),d);
    }
    alignas(32) float v[8];_mm256_store_ps(v,_mm256_add_ps(_mm256_add_ps(a,b),_mm256_add_ps(c,d)));
    float s=0;for(float z:v)s+=z;for(;k<n;++k)s+=w[k]*x[k];_mm256_zeroupper();return s;
}
}
