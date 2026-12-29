// Fuse SwiGLU and group32 A8 packing directly between resident GEMVs.
// Params: low 16 bits = FFN size, upper 16 bits = output width.
StructuredBuffer<float> Gate : register(t0);
StructuredBuffer<float> Up : register(t1);
RWStructuredBuffer<uint> A : register(u0);
cbuffer Params : register(b0) { uint Dims; };
groupshared float magnitudes[32];
groupshared float values[32];
groupshared uint quantized[32];
[numthreads(32,1,1)]
void main(uint3 group:SV_GroupID,uint3 tid:SV_GroupThreadID){
    uint h=Dims&65535u,d=Dims>>16,i=group.x*32+tid.x;
    precise float v=(Gate[i]/(1.0f+exp(-Gate[i])))*Up[i];
    values[tid.x]=v;magnitudes[tid.x]=abs(v);
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=16;step>0;step>>=1){
        if(tid.x<step)magnitudes[tid.x]=max(magnitudes[tid.x],magnitudes[tid.x+step]);
        GroupMemoryBarrierWithGroupSync();
    }
    precise float scale=magnitudes[0]>0?magnitudes[0]/127.0f:1.0f;
    if(scale==0)scale=1;
    precise float q=values[tid.x]/scale;
    int qi=int(clamp(sign(q)*floor(abs(q)+0.5f),-127.0f,127.0f));
    quantized[tid.x]=uint(qi)&255u;
    GroupMemoryBarrierWithGroupSync();
    if(tid.x<8){
        uint j=tid.x*4;
        A[2+group.x*8+tid.x]=quantized[j]|(quantized[j+1]<<8)|(quantized[j+2]<<16)|(quantized[j+3]<<24);
    }
    if(tid.x==0){A[2+h/4+group.x]=asuint(scale);if(group.x==0){A[0]=d;A[1]=h;}}
}
