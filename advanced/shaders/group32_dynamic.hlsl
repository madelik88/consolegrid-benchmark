// Generalized W4A8 group32 GEMV. A header: rows, cols; packed activations; scales.
// W: all packed rows, then all FP32 scales. Mode 0: logits, mode 1: tile maxima.
StructuredBuffer<uint> A : register(t0);
StructuredBuffer<uint> W : register(t1);
RWStructuredBuffer<uint> Y : register(u0);
cbuffer Params : register(b0) { uint Mode; };
groupshared float scores[64];
groupshared uint ids[64];
uint expand4(uint x){
    uint y=0;
    [unroll] for(uint j=0;j<4;++j){
        uint v=(x>>(j*4))&15u;
        y|=((v>=8u)?(v|240u):v)<<(j*8);
    }
    return y;
}
[numthreads(64,1,1)]
void main(uint3 group:SV_GroupID,uint3 tid:SV_GroupThreadID){
    uint rows=A[0], cols=A[1], stride=cols/8, groups=cols/32;
    uint row=group.x*64+tid.x;
    precise float score=-3.402823466e+38;
    if(row<rows){
        score=0.0;
        for(uint g=0;g<groups;++g){
            int sum=0;
            [unroll] for(uint j=0;j<4;++j){
                uint i=g*4+j,w=W[row*stride+i];
                sum=dot4add_i8packed(A[2+i*2],expand4(w),sum);
                sum=dot4add_i8packed(A[3+i*2],expand4(w>>16),sum);
            }
            precise float v=float(sum)*asfloat(A[2+cols/4+g]);
            precise float term=v*asfloat(W[rows*stride+row*groups+g]);
            score=score+term;
        }
        if(Mode==0)Y[row]=asuint(score);
    }
    if(Mode==0)return;
    scores[tid.x]=score;ids[tid.x]=row<rows?row:0xffffffff;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=32;step>0;step>>=1){
        if(tid.x<step){
            uint j=tid.x+step;
            if(scores[j]>scores[tid.x]||(scores[j]==scores[tid.x]&&ids[j]<ids[tid.x])){
                scores[tid.x]=scores[j];ids[tid.x]=ids[j];
            }
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if(tid.x==0){Y[2*group.x]=asuint(scores[0]);Y[2*group.x+1]=ids[0];}
}
