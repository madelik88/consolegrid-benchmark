// FP32 bounded transformer primitives. One group per token (RMS) or token/head.
StructuredBuffer<float> A : register(t0);
StructuredBuffer<float> B : register(t1);
RWStructuredBuffer<float> Output : register(u0);
cbuffer Params : register(b0) { uint packed; };
groupshared float scratch[128];
groupshared float norm;
[numthreads(128,1,1)]
void main(uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    uint op=packed&3u, tokens=((packed>>2)&127u)+1u;
    uint heads=((packed>>9)&7u)+1u, dim=((packed>>12)&127u)+1u;
    uint offset=(packed>>19)&127u;
    uint width=heads*dim, token=group.x, head=group.y;
    uint at=(token*heads+head)*dim;
    if(op==0u) {
        float sum=0;
        for(uint i=lane;i<width;i+=128u) { float x=A[token*width+i]; sum+=x*x; }
        scratch[lane]=sum;
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint stride=64;stride>0;stride>>=1) {
            if(lane<stride) scratch[lane]+=scratch[lane+stride];
            GroupMemoryBarrierWithGroupSync();
        }
        float scale=rsqrt(scratch[0]/float(width)+1e-6f);
        for(uint i=lane;i<width;i+=128u) Output[token*width+i]=A[token*width+i]*scale*B[i];
    } else if(op==1u) {
        if(lane<dim/2u) {
            uint halfDim=dim/2u;
            float angle=B[token]*pow(10000.0f,-float(lane)/float(halfDim));
            float s,c; sincos(angle,s,c);
            float x=A[at+lane], y=A[at+lane+halfDim];
            Output[at+lane]=x*c-y*s;
            Output[at+lane+halfDim]=y*c+x*s;
        }
    } else if(op==2u) {
        // B is [all K, all V], layout [tokens,heads,dim].
        uint valid=offset+token+1u, keys=offset+tokens;
        float score=-3.402823e38f;
        if(lane<valid) {
            score=0;
            uint key=(lane*heads+head)*dim;
            for(uint j=0;j<dim;++j) score+=A[at+j]*B[key+j];
            score*=rsqrt(float(dim));
        }
        scratch[lane]=score;
        GroupMemoryBarrierWithGroupSync();
        if(lane==0u) {
            float m=scratch[0];
            for(uint j=1;j<valid;++j) m=max(m,scratch[j]);
            float sum=0;
            for(uint j=0;j<valid;++j) { scratch[j]=exp(scratch[j]-m); sum+=scratch[j]; }
            norm=1.0f/sum;
        }
        GroupMemoryBarrierWithGroupSync();
        if(lane<dim) {
            float sum=0;
            for(uint j=0;j<valid;++j) sum+=scratch[j]*B[keys*width+(j*heads+head)*dim+lane];
            Output[at+lane]=sum*norm;
        }
    } else {
        if(lane<dim) {
            float g=A[at+lane];
            Output[at+lane]=(g/(1.0f+exp(-clamp(g,-80.0f,80.0f))))*B[at+lane];
        }
    }
}
