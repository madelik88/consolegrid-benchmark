// Bounded Stories260K decoder: D=64, Q heads=8, KV heads=4, head=8, FF=172.
// 128-token session cache. Adjacent-pair RoPE. Weights input-major.
StructuredBuffer<float> X : register(t0);
StructuredBuffer<float> W : register(t1);
RWStructuredBuffer<float> S : register(u0);
cbuffer Params : register(b0) { uint packed; };
static const uint N=8192,Q=16384,C=24576,R=32768,F=40960;
static const uint WQ=64,WK=4160,WV=6208,WO=8256,WN2=12352,WG=12416,WU=23424,WD=34432;
groupshared float scratch[128];
groupshared float inverseSum;
[numthreads(128,1,1)]
void main(uint3 group : SV_GroupID,uint lane : SV_GroupIndex) {
    uint op=packed&15u,offset=(packed>>11)&127u,layer=(packed>>18)&7u;
    uint wb=layer*45440u,K=62976u+layer*8192u,V=K+4096u;
    uint token=group.x,row=token*64u,cache=(offset+token)*32u;
    if(op==0u || op==5u){
        float a=0;
        if(lane<64u)a=op==0u?(layer==0u?X[row+lane]:S[row+lane]):S[R+row+lane];
        scratch[lane]=a*a;
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint stride=64;stride>0;stride>>=1){
            if(lane<stride)scratch[lane]+=scratch[lane+stride];
            GroupMemoryBarrierWithGroupSync();
        }
        if(lane<64u)S[N+row+lane]=a*rsqrt(scratch[0]/64.0f+1e-5f)*W[wb+(op==0u?0u:WN2)+lane];
    }else if(op==1u){
        if(lane<64u){
            float q=0,k=0,v=0;
            [loop] for(uint j=0;j<64u;++j){
                float a=S[N+row+j];q+=a*W[wb+WQ+j*64u+lane];
                if(lane<32u){k+=a*W[wb+WK+j*32u+lane];v+=a*W[wb+WV+j*32u+lane];}
            }
            S[Q+row+lane]=q;
            if(lane<32u){S[K+cache+lane]=k;S[V+cache+lane]=v;}
        }
    }else if(op==2u){
        if(lane<32u){
            uint j=2u*lane;
            float angle=float(offset+token)*pow(10000.0f,-float(j%8u)/8.0f);
            float sn,cs;sincos(angle,sn,cs);
            float a=S[Q+row+j],b=S[Q+row+j+1u];
            S[Q+row+j]=a*cs-b*sn;S[Q+row+j+1u]=a*sn+b*cs;
            if(j<32u){a=S[K+cache+j];b=S[K+cache+j+1u];S[K+cache+j]=a*cs-b*sn;S[K+cache+j+1u]=a*sn+b*cs;}
        }
    }else if(op==3u){
        uint h=group.y*8u,kh=(group.y/2u)*8u,valid=offset+token+1u;
        float score=-3.402823e38f;
        if(lane<valid){
            score=0;
            [unroll] for(uint j=0;j<8u;++j)score+=S[Q+row+h+j]*S[K+lane*32u+kh+j];
            score*=rsqrt(8.0f);
        }
        scratch[lane]=score;GroupMemoryBarrierWithGroupSync();
        if(lane==0u){
            float m=scratch[0],sum=0;
            [loop] for(uint j=1;j<valid;++j)m=max(m,scratch[j]);
            [loop] for(uint j=0;j<valid;++j){scratch[j]=exp(scratch[j]-m);sum+=scratch[j];}
            inverseSum=1.0f/sum;
        }
        GroupMemoryBarrierWithGroupSync();
        if(lane<8u){
            float a=0;
            [loop] for(uint j=0;j<valid;++j)a+=scratch[j]*S[V+j*32u+kh+lane];
            S[C+row+h+lane]=a*inverseSum;
        }
    }else if(op==4u){
        if(lane<64u){
            float a=0;
            [loop] for(uint j=0;j<64u;++j)a+=S[C+row+j]*W[wb+WO+j*64u+lane];
            S[R+row+lane]=(layer==0u?X[row+lane]:S[row+lane])+a;
        }
    }else if(op==6u){
        [loop] for(uint col=lane;col<172u;col+=128u){
            float gate=0,up=0;
            [loop] for(uint j=0;j<64u;++j){float a=S[N+row+j];gate+=a*W[wb+WG+j*172u+col];up+=a*W[wb+WU+j*172u+col];}
            S[F+token*172u+col]=gate/(1.0f+exp(-clamp(gate,-80.0f,80.0f)))*up;
        }
    }else if(op==7u){
        if(lane<64u){
            float a=0;
            [loop] for(uint j=0;j<172u;++j)a+=S[F+token*172u+j]*W[wb+WD+j*64u+lane];
            S[row+lane]=S[R+row+lane]+a;
        }
    }
}
