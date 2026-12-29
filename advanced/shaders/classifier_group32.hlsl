// Fixed TinyStories classifier: four lanes per row, 16 rows per group.
// Packed W4 in W[0 .. 32000*(N/8)-1]; group32 FP32 scales appended.
// A is signed A8 packed, followed by nine FP32 activation scales.
// Each group emits the maximum logit and smallest tied row index.
StructuredBuffer<uint> A : register(t0);
StructuredBuffer<uint> W : register(t1);
RWStructuredBuffer<uint> Y : register(u0);
cbuffer Params : register(b0) { uint N; };
groupshared int partial[576];
groupshared float scores[16];
groupshared uint ids[16];
uint expand4(uint x) {
    uint y=0;
    [unroll] for(uint j=0;j<4;++j){
        uint v=(x>>(j*4))&15u;
        uint b=(v>=8u)?(v|240u):v;
        y|=b<<(j*8);
    }
    return y;
}
[numthreads(64,1,1)]
void main(uint3 group:SV_GroupID,uint3 tid:SV_GroupThreadID){
    uint lane=tid.x%4, slot=tid.x/4,row=group.x*16+slot;
    uint stride=N/8;
    // Nine 32-weight groups in the fixed 288-column classifier.
    [unroll] for(uint j=0;j<9;++j){
        uint i=j*4+lane,w=W[row*stride+i];
        int q=dot4add_i8packed(A[i*2],expand4(w),0);
        partial[j*64+tid.x]=dot4add_i8packed(A[i*2+1],expand4(w>>16),q);
    }
    GroupMemoryBarrierWithGroupSync();
    if(lane==0){
        precise float score=0.0;
        [unroll] for(uint j=0;j<9;++j){
            uint i=j*64+tid.x;
            int total=partial[i]+partial[i+1]+partial[i+2]+partial[i+3];
            precise float v=float(total)*asfloat(A[N/4+j]);
            precise float term=v*asfloat(W[32000*stride+row*9+j]);
            score=score+term;
        }
        scores[slot]=score;ids[slot]=row;
    }
    GroupMemoryBarrierWithGroupSync();
    [unroll] for(uint step=8;step>0;step>>=1){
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
