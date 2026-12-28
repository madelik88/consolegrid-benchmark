// Register-blocked FP32 GEMM + ReLU: 32x32 output, K tile 16.
// 64 lanes, 16 outputs per lane; no shader model 6 or native FP16 required.
StructuredBuffer<float> A : register(t0);
StructuredBuffer<float> B : register(t1);
RWStructuredBuffer<float> C : register(u0);
cbuffer Params : register(b0) { uint N; };
groupshared float tileA[32][16];
groupshared float tileB[16][32];

[numthreads(8,8,1)]
void main(uint3 group : SV_GroupID, uint3 lane : SV_GroupThreadID) {
    uint tid=lane.y*8+lane.x;
    uint row0=group.y*32, col0=group.x*32;
    uint row=row0+lane.y, col=col0+lane.x;
    float4 s0=0, s1=0, s2=0, s3=0;
    for(uint tile=0; tile<N; tile+=16) {
        [unroll] for(uint j=0; j<8; ++j) {
            uint idx=tid+j*64;
            uint ar=idx/16, ak=idx%16;
            uint bk=idx/32, bc=idx%32;
            uint ra=row0+ar, ka=tile+ak, kb=tile+bk, cb=col0+bc;
            tileA[ar][ak]=(ra<N && ka<N)?A[ra*N+ka]:0.0f;
            tileB[bk][bc]=(kb<N && cb<N)?B[kb*N+cb]:0.0f;
        }
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint k=0;k<16;++k) {
            float4 b=float4(tileB[k][lane.x],tileB[k][lane.x+8],
                            tileB[k][lane.x+16],tileB[k][lane.x+24]);
            s0+=tileA[lane.y][k]*b;
            s1+=tileA[lane.y+8][k]*b;
            s2+=tileA[lane.y+16][k]*b;
            s3+=tileA[lane.y+24][k]*b;
        }
        GroupMemoryBarrierWithGroupSync();
    }
    s0=max(s0,0.0f); s1=max(s1,0.0f); s2=max(s2,0.0f); s3=max(s3,0.0f);
    [unroll] for(uint c=0;c<4;++c) {
        uint cc=col+c*8;
        if(cc<N) {
            if(row<N) C[row*N+cc]=s0[c];
            if(row+8<N) C[(row+8)*N+cc]=s1[c];
            if(row+16<N) C[(row+16)*N+cc]=s2[c];
            if(row+24<N) C[(row+24)*N+cc]=s3[c];
        }
    }
}
