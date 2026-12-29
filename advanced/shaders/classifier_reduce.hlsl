// Final reduction of 2000 tile maxima. Equal values select the lower token ID.
StructuredBuffer<uint> A : register(t0);
RWStructuredBuffer<uint> Y : register(u0);
cbuffer Params : register(b0) { uint N; };
groupshared float scores[64];
groupshared uint ids[64];
[numthreads(64,1,1)]
void main(uint3 tid:SV_GroupThreadID){
    float best=-3.402823466e+38;
    uint id=0xffffffff;
    for(uint i=tid.x;i<N;i+=64){
        float v=asfloat(A[2*i]);uint row=A[2*i+1];
        if(v>best||(v==best&&row<id)){best=v;id=row;}
    }
    scores[tid.x]=best;ids[tid.x]=id;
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
    if(tid.x==0){Y[0]=asuint(scores[0]);Y[1]=ids[0];}
}
