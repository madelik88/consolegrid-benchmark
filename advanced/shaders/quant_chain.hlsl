// Fixed-point dense synthetic network: W4A8, integer accumulation and
// deterministic requantization, no intermediate CPU readbacks.
StructuredBuffer<int> A : register(t0);
StructuredBuffer<uint> W : register(t1);
RWStructuredBuffer<int> Y : register(u0);
cbuffer Params : register(b0){uint N;};
groupshared int partial[64];
uint packA(uint k){
    uint p=0;
    [unroll] for(uint j=0;j<4;++j)p|=(uint(A[k+j])&255u)<<(j*8);
    return p;
}
uint expand4(uint x){
    uint p=0;
    [unroll] for(uint j=0;j<4;++j){
        uint v=(x>>(j*4))&15u;
        uint b=(v>=8u)?(v|240u):v;
        p|=b<<(j*8);
    }
    return p;
}
int requant(int s){
    int div=N==1024u?128:256;
    int a=s>=0?(s+div/2)/div:-((-s+div/2)/div);
    return clamp(a,-127,127);
}
[numthreads(64,1,1)]
void main(uint3 g:SV_GroupID,uint3 tid:SV_GroupThreadID){
    uint stride=N/8,lane=tid.x;
    int sum=0;
    for(uint i=lane;i<stride;i+=64){
        uint w=W[g.x*stride+i];
        sum=dot4add_i8packed(packA(i*8),expand4(w),sum);
        sum=dot4add_i8packed(packA(i*8+4),expand4(w>>16),sum);
    }
    if(WaveGetLaneCount()==64){
        int total=WaveActiveSum(sum);
        if(WaveIsFirstLane())Y[g.x]=requant(total);
        return;
    }
    partial[lane]=sum;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=32;step>0;step>>=1){
        if(lane<step)partial[lane]+=partial[lane+step];
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane==0)Y[g.x]=requant(partial[0]);
}
