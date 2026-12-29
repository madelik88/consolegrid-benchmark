// Weight-only signed INT8, per-output FP32 scales and biases.
// Integer unpack, FP32 accumulation; no native INT8 dot-product claim.
// 32x32 output tile, 16 values per lane, output-major weights.
// Third (10-output) layer retains the original 16x16 kernel.
StructuredBuffer<float> Inputs : register(t0);
StructuredBuffer<uint> Weights : register(t1);
RWStructuredBuffer<float> Outputs : register(u0);
cbuffer Params : register(b0) { uint Range; };
groupshared float tileA[32][16];
groupshared float tileB[16][33];
void dense(uint3 group,uint3 lane,uint K,uint W,uint SCALE,uint BIAS,bool first) {
    uint count=Range>>16;
    uint offset=first?(Range&65535u):0u;
    uint tid=lane.y*8+lane.x;
    uint row0=group.y*32,col0=group.x*32;
    uint row=row0+lane.y,col=col0+lane.x;
    float4 s0=0,s1=0,s2=0,s3=0;
    [loop] for(uint base=0;base<K;base+=16){
        [unroll] for(uint j=0;j<8;++j){
            uint idx=tid+j*64;
            uint r=idx/16,k=idx%16;
            tileA[r][k]=0;
            [branch] if(row0+r<count)
                tileA[r][k]=Inputs[(offset+row0+r)*K+base+k];
            // Both inputs and output-major weight rows load contiguous K.
            uint pos=(col0+r)*K+base+k;
            uint packed=Weights[W+pos/4];
            uint u=(packed>>((pos&3)*8))&255u;
            tileB[k][r]=float(int(u)-((u>=128u)?256:0));
        }
        GroupMemoryBarrierWithGroupSync();
        [unroll] for(uint k=0;k<16;++k){
            float4 b=float4(tileB[k][lane.x],tileB[k][lane.x+8],tileB[k][lane.x+16],tileB[k][lane.x+24]);
            s0+=tileA[lane.y][k]*b;
            s1+=tileA[lane.y+8][k]*b;
            s2+=tileA[lane.y+16][k]*b;
            s3+=tileA[lane.y+24][k]*b;
        }
        GroupMemoryBarrierWithGroupSync();
    }
    [unroll] for(uint c=0;c<4;++c){
        uint cc=col+c*8;
        float bias=asfloat(Weights[BIAS+cc]);
        float scale=asfloat(Weights[SCALE+cc]);
        if(row<count) Outputs[row*1024+cc]=max(0.0f,s0[c]*scale+bias);
        if(row+8<count) Outputs[(row+8)*1024+cc]=max(0.0f,s1[c]*scale+bias);
        if(row+16<count) Outputs[(row+16)*1024+cc]=max(0.0f,s2[c]*scale+bias);
        if(row+24<count) Outputs[(row+24)*1024+cc]=max(0.0f,s3[c]*scale+bias);
    }
}
[numthreads(8,8,1)]
void layer1(uint3 g:SV_GroupID,uint3 t:SV_GroupThreadID){dense(g,t,64,0,16384,17408,true);}
[numthreads(8,8,1)]
void layer2(uint3 g:SV_GroupID,uint3 t:SV_GroupThreadID){dense(g,t,1024,18432,280576,281600,false);}
