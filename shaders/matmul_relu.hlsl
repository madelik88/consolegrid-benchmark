StructuredBuffer<float> A : register(t0);
StructuredBuffer<float> B : register(t1);
RWStructuredBuffer<float> C : register(u0);
cbuffer Params : register(b0) { uint N; };
groupshared float tileA[16][16];
groupshared float tileB[16][16];
[numthreads(16,16,1)]
void main(uint3 id:SV_DispatchThreadID, uint3 lane:SV_GroupThreadID) {
    float sum=0;
    for(uint tile=0;tile<N;tile+=16) {
        uint ak=tile+lane.x, bk=tile+lane.y;
        tileA[lane.y][lane.x]=(id.y<N && ak<N)?A[id.y*N+ak]:0;
        tileB[lane.y][lane.x]=(id.x<N && bk<N)?B[bk*N+id.x]:0;
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint k=0;k<16;k++) sum+=tileA[lane.y][k]*tileB[k][lane.x];
        GroupMemoryBarrierWithGroupSync();
    }
    if(id.x<N && id.y<N) C[id.y*N+id.x]=max(sum,0.0f);
}
