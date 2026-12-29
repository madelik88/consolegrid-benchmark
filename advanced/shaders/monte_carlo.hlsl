// Deterministic integer-grid quarter-circle integration.
RWStructuredBuffer<uint> Counts : register(u0);
cbuffer Params : register(b0) { uint Seed; };
groupshared uint partial[128];
uint mix32(uint x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    return x ^ (x >> 16);
}
[numthreads(128,1,1)]
void main(uint3 group : SV_GroupID, uint3 lane : SV_GroupThreadID) {
    uint count=0;
    [loop] for(uint j=0;j<64;++j) {
        uint i=group.x*8192u+j*128u+lane.x;
        uint x=mix32(Seed+2u*i)&32767u;
        uint y=mix32(Seed+2u*i+1u)&32767u;
        count += (x*x+y*y <= 1073741824u) ? 1u : 0u;
    }
    partial[lane.x]=count;
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=0;step<7;++step) {
        uint stride=64u>>step;
        if(lane.x<stride) partial[lane.x]+=partial[lane.x+stride];
        GroupMemoryBarrierWithGroupSync();
    }
    if(lane.x==0) Counts[group.x]=partial[0];
}

