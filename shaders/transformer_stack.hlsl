// Fixed FP32 decoder stack: D=128, H=4, head=32, FF=256, context<=128.
// One immutable weight SRV and one scratch/cache UAV. UAV barrier between stages.
StructuredBuffer<float> X : register(t0);
StructuredBuffer<float> W : register(t1);
RWStructuredBuffer<float> S : register(u0);
cbuffer Params : register(b0) { uint packed; };
static const uint N=16384,Q=32768,C=49152,R=65536,F=81920;
static const uint WQ=128,WK=16512,WV=32896,WO=49280,WN2=65664,WG=65792,WU=98560,WD=131328;
groupshared float scratch[128];
groupshared float inverseSum;
[numthreads(128,1,1)]
void main(uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    uint op=packed&15u, offset=(packed>>11)&127u, layer=(packed>>18)&7u;
    uint wb=layer*164096u;
    uint K=114688u+layer*32768u, V=K+16384u;
    uint token=group.x, row=token*128u, cache=(offset+token)*128u;
    if(op==0u || op==5u) {
        float a=op==0u?(layer==0u?X[row+lane]:S[row+lane]):S[R+row+lane];
        scratch[lane]=a*a;
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint stride=64;stride>0;stride>>=1) {
            if(lane<stride) scratch[lane]+=scratch[lane+stride];
            GroupMemoryBarrierWithGroupSync();
        }
        S[N+row+lane]=a*rsqrt(scratch[0]/128.0f+1e-6f)*W[wb+(op==0u?0u:WN2)+lane];
    } else if(op==1u) {
        float q=0,k=0,v=0;
        [loop] for(uint j=0;j<128u;++j) {
            float a=S[N+row+j];uint w=j*128u+lane;
            q+=a*W[wb+WQ+w];k+=a*W[wb+WK+w];v+=a*W[wb+WV+w];
        }
        S[Q+row+lane]=q;S[K+cache+lane]=k;S[V+cache+lane]=v;
    } else if(op==2u) {
        if(lane<64u) {
            uint head=lane/16u, j=lane%16u, a=head*32u+j, b=a+16u;
            float angle=float(offset+token)*pow(10000.0f,-float(j)/16.0f);
            float sn,cs;sincos(angle,sn,cs);
            float qa=S[Q+row+a],qb=S[Q+row+b],ka=S[K+cache+a],kb=S[K+cache+b];
            S[Q+row+a]=qa*cs-qb*sn;S[Q+row+b]=qb*cs+qa*sn;
            S[K+cache+a]=ka*cs-kb*sn;S[K+cache+b]=kb*cs+ka*sn;
        }
    } else if(op==3u) {
        uint h=group.y*32u, valid=offset+token+1u;
        float score=-3.402823e38f;
        if(lane<valid) {
            score=0;
            [loop] for(uint j=0;j<32u;++j) score+=S[Q+row+h+j]*S[K+lane*128u+h+j];
            score*=rsqrt(32.0f);
        }
        scratch[lane]=score;
        GroupMemoryBarrierWithGroupSync();
        if(lane==0u) {
            float m=scratch[0],sum=0;
            [loop] for(uint j=1;j<valid;++j) m=max(m,scratch[j]);
            [loop] for(uint j=0;j<valid;++j) {scratch[j]=exp(scratch[j]-m);sum+=scratch[j];}
            inverseSum=1.0f/sum;
        }
        GroupMemoryBarrierWithGroupSync();
        if(lane<32u) {
            float a=0;
            [loop] for(uint j=0;j<valid;++j) a+=scratch[j]*S[V+j*128u+h+lane];
            S[C+row+h+lane]=a*inverseSum;
        }
    } else if(op==4u) {
        float a=0;
        [loop] for(uint j=0;j<128u;++j) a+=S[C+row+j]*W[wb+WO+j*128u+lane];
        S[R+row+lane]=(layer==0u?X[row+lane]:S[row+lane])+a;
    } else if(op==6u) {
        [unroll] for(uint part=0;part<2u;++part) {
            uint col=lane+part*128u;float gate=0,up=0;
            [loop] for(uint j=0;j<128u;++j) {
                float a=S[N+row+j];uint w=j*256u+col;
                gate+=a*W[wb+WG+w];up+=a*W[wb+WU+w];
            }
            S[F+token*256u+col]=gate/(1.0f+exp(-clamp(gate,-80.0f,80.0f)))*up;
        }
    } else if(op==7u) {
        float a=0;
        [loop] for(uint j=0;j<256u;++j) a+=S[F+token*256u+j]*W[wb+WD+j*128u+lane];
        S[row+lane]=S[R+row+lane]+a;
    }
}
