#include "tiny_llm.h"
#include <immintrin.h>
namespace cg { namespace tiny {
float simdDot(const float* a,const float* b,int n){
    __m256 s0=_mm256_setzero_ps(),s1=s0;int i=0;
    for(;i+16<=n;i+=16){
        s0=_mm256_fmadd_ps(_mm256_loadu_ps(a+i),_mm256_loadu_ps(b+i),s0);
        s1=_mm256_fmadd_ps(_mm256_loadu_ps(a+i+8),_mm256_loadu_ps(b+i+8),s1);
    }
    for(;i+8<=n;i+=8)s0=_mm256_fmadd_ps(_mm256_loadu_ps(a+i),_mm256_loadu_ps(b+i),s0);
    float lane[8];_mm256_storeu_ps(lane,_mm256_add_ps(s0,s1));float sum=0;for(float v:lane)sum+=v;
    for(;i<n;++i)sum+=a[i]*b[i];
    _mm256_zeroupper();return sum;
}
}}
