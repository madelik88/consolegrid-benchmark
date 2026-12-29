// One group per output row. W8/W4 packed two's complement, A8 signed.
// The SM6 path uses a packed dot intrinsic and a Wave64 reduction when available.
StructuredBuffer<uint> A : register(t0);
StructuredBuffer<uint> W : register(t1);
RWStructuredBuffer<int> Y : register(u0);
cbuffer Params : register(b0) { uint N; };
groupshared int partial[64];
int sx8(uint x){return int(x&127u)-int(x&128u);}
uint expand4(uint x) {
    uint y=0;
    [unroll] for(uint j=0;j<4;++j){
        uint v=(x>>(j*4))&15u;
        uint b=(v>=8u)?(v|240u):v;
        y|=b<<(j*8);
    }
    return y;
}
int dotPacked(uint a,uint b,int s){
#if SM6
    return dot4add_i8packed(a,b,s);
#else
    [unroll] for(uint j=0;j<4;++j)s+=sx8(a>>(j*8))*sx8(b>>(j*8));
    return s;
#endif
}
[numthreads(64,1,1)]
void main(uint3 group:SV_GroupID,uint3 tid:SV_GroupThreadID){
    uint lane=tid.x,row=group.x;
    int sum=0;
#if Q4
    uint stride=N/8;
    for(uint i=lane;i<stride;i+=64){
        uint w=W[row*stride+i];
        sum=dotPacked(A[i*2],expand4(w),sum);
        sum=dotPacked(A[i*2+1],expand4(w>>16),sum);
    }
#else
    uint stride=N/4;
    for(uint i=lane;i<stride;i+=64)sum=dotPacked(A[i],W[row*stride+i],sum);
#endif
#if SM6
    // Uniform branch; use groupshared fallback on other wave widths.
    if(WaveGetLaneCount()==64){
        int total=WaveActiveSum(sum);
        if(WaveIsFirstLane())Y[row]=total;
        return;
    }
#endif
    partial[lane]=sum;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=32;step>0;step>>=1){
        if(lane<step)partial[lane]+=partial[lane+step];
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0)Y[row]=partial[0];
}
