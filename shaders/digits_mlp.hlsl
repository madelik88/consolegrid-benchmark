// 64 input features -> 64 ReLU hidden units -> 10 raw logits.
// one threadgroup per image; weights are output-major, biases separate.
StructuredBuffer<float> Inputs : register(t0);
StructuredBuffer<float> Weights : register(t1);
RWStructuredBuffer<float> Logits : register(u0);
cbuffer Params : register(b0) { uint First; };
groupshared float hidden[64];
[numthreads(64,1,1)]
void main(uint3 group : SV_GroupID, uint3 lane : SV_GroupThreadID) {
    uint i=lane.x;
    float h=Weights[4096+i];
    [loop] for(uint j=0;j<64;++j)
        h += Inputs[(First+group.x)*64+j]*Weights[i*64+j];
    hidden[i]=max(h,0.0f);
    GroupMemoryBarrierWithGroupSync();
    if(i<10){
        float v=Weights[4800+i];
        [loop] for(uint k=0;k<64;++k)
            v += hidden[k]*Weights[4160+i*64+k];
        Logits[group.x*10+i]=v;
    }
}
