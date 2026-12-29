#include "performance.h"
#include <immintrin.h>
#include <thread>
#include <algorithm>
#include <stdexcept>
namespace cg {
// Row blocks preserve A/B/C row-major layout and share B loads among four rows.
// Each vector holds 8 independent output columns. All tail elements are covered.
std::vector<float> multiplyAvx2(const Matrices& m,unsigned threads){
    const unsigned n=m.n;
    if(!n||n>1024||m.a.size()!=size_t(n)*n||m.b.size()!=size_t(n)*n||!threads)
        throw std::invalid_argument("AVX2 matrix dimensions");
    std::vector<float> c(size_t(n)*n);
    const unsigned blocks=(n+3)/4;
    threads=std::min(blocks,threads);
    auto work=[&](unsigned begin,unsigned end){
        for(unsigned block=begin;block<end;++block){
            const unsigned row=block*4;
            if(row+4<=n){
                unsigned j=0;
                for(;j+8<=n;j+=8){
                    __m256 s0=_mm256_setzero_ps(),s1=s0,s2=s0,s3=s0;
                    for(unsigned k=0;k<n;++k){
                        const __m256 b=_mm256_loadu_ps(m.b.data()+size_t(k)*n+j);
                        s0=_mm256_fmadd_ps(_mm256_set1_ps(m.a[size_t(row)*n+k]),b,s0);
                        s1=_mm256_fmadd_ps(_mm256_set1_ps(m.a[size_t(row+1)*n+k]),b,s1);
                        s2=_mm256_fmadd_ps(_mm256_set1_ps(m.a[size_t(row+2)*n+k]),b,s2);
                        s3=_mm256_fmadd_ps(_mm256_set1_ps(m.a[size_t(row+3)*n+k]),b,s3);
                    }
                    _mm256_storeu_ps(c.data()+size_t(row)*n+j,s0);
                    _mm256_storeu_ps(c.data()+size_t(row+1)*n+j,s1);
                    _mm256_storeu_ps(c.data()+size_t(row+2)*n+j,s2);
                    _mm256_storeu_ps(c.data()+size_t(row+3)*n+j,s3);
                }
                for(unsigned r=row;r<row+4;++r)for(unsigned col=j;col<n;++col){
                    float sum=0;for(unsigned k=0;k<n;++k)sum+=m.a[size_t(r)*n+k]*m.b[size_t(k)*n+col];c[size_t(r)*n+col]=sum;
                }
            }else{
                for(unsigned r=row;r<n;++r)for(unsigned col=0;col<n;++col){
                    float sum=0;for(unsigned k=0;k<n;++k)sum+=m.a[size_t(r)*n+k]*m.b[size_t(k)*n+col];c[size_t(r)*n+col]=sum;
                }
            }
        }
        _mm256_zeroupper();
    };
    if(threads==1)work(0,blocks);
    else{
        std::vector<std::thread> pool;
        try{for(unsigned i=0;i<threads;++i)pool.emplace_back(work,blocks*i/threads,blocks*(i+1)/threads);}
        catch(...){for(auto& t:pool)if(t.joinable())t.join();throw;}
        for(auto& t:pool)t.join();
    }
    return c;
}
}
