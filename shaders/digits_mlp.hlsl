// Fixed 64->1024->1024->10 model; tiled GEMM with fused bias/ReLU.
// Entry points specialize dimensions. Packed request: low16 input offset,
// high16 row count. Intermediate buffers always start at row zero.
StructuredBuffer<float> Inputs : register(t0);
StructuredBuffer<float> Weights : register(t1);
RWStructuredBuffer<float> Outputs : register(u0);
cbuffer Params : register(b0) { uint Range; };
groupshared float A[16][16];
groupshared float B[16][16];
void dense(uint3 group, uint3 lane, uint K, uint N, uint W, uint BIAS, bool first, bool relu) {
    uint count=Range>>16;
    uint offset=first?(Range&65535u):0u;
    uint row=group.y*16+lane.y;
    uint col=group.x*16+lane.x;
    float sum=0;
    [loop] for(uint base=0;base<K;base+=16){
        uint k=base+lane.x;
        A[lane.y][lane.x]=0.0f;
        [branch] if(row<count) A[lane.y][lane.x]=Inputs[(offset+row)*K+k];
        uint weightCol=group.x*16+lane.y;
        B[lane.y][lane.x]=0.0f;
        [branch] if(weightCol<N) B[lane.y][lane.x]=Weights[W+weightCol*K+k];
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint i=0;i<16;++i)sum+=A[lane.y][i]*B[lane.x][i];
        GroupMemoryBarrierWithGroupSync();
    }
    if(row<count && col<N){
        sum+=Weights[BIAS+col];
        Outputs[row*N+col]=relu?max(0.0f,sum):sum;
    }
}
[numthreads(16,16,1)]
void layer1(uint3 g:SV_GroupID,uint3 t:SV_GroupThreadID){dense(g,t,64,1024,0,65536,true,true);}
[numthreads(16,16,1)]
void layer2(uint3 g:SV_GroupID,uint3 t:SV_GroupThreadID){dense(g,t,1024,1024,66560,1115136,false,true);}
[numthreads(16,16,1)]
void layer3(uint3 g:SV_GroupID,uint3 t:SV_GroupThreadID){dense(g,t,1024,10,1116160,1126400,false,false);}
