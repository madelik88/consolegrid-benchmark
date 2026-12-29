import sys,struct,subprocess,tempfile
from pathlib import Path
import numpy as np
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root))
from import_gguf import GGUF,convert
def st(x):
    if isinstance(x,str):x=x.encode()
    return struct.pack('<Q',len(x))+x
def u(n):return struct.pack('<I',n)
def val(x):
    if isinstance(x,bytes):return u(8)+st(x)
    if isinstance(x,float):return u(6)+struct.pack('<f',x)
    if isinstance(x,list):
        if isinstance(x[0],bytes):return u(9)+u(8)+struct.pack('<Q',len(x))+b''.join(st(y) for y in x)
        return u(9)+u(6)+struct.pack('<Q',len(x))+struct.pack('<'+'f'*len(x),*x)
    return u(4)+u(x)
d,h,l,heads,kv,v=64,96,2,4,2,259;k=d//heads*kv
tokens=[b'<unk>',b'<s>',b'</s>']+[bytes([n]) for n in range(256)]
meta={'general.architecture':b'llama','llama.embedding_length':d,'llama.feed_forward_length':h,'llama.block_count':l,'llama.attention.head_count':heads,'llama.attention.head_count_kv':kv,'llama.context_length':256,'llama.attention.layer_norm_rms_epsilon':1e-6,'llama.rope.freq_base':10000.,'tokenizer.ggml.model':b'llama','tokenizer.ggml.tokens':tokens,'tokenizer.ggml.scores':[float(i) for i in range(v)]}
rng=np.random.default_rng(42)
tensors={}
def add(name,r,c=None,kind=2):
    if c is None:tensors[name]=((r,),0,np.ones(r,dtype='<f4').tobytes());return
    if kind==2:
        q=rng.integers(0,256,(r*c//32,16),dtype=np.uint8)
        scales=np.full((len(q),1),.01,dtype='<f2').view('u1')
        raw=np.concatenate((scales,q),axis=1).tobytes()
    elif kind==8:
        q=rng.integers(-127,128,(r*c//32,32),dtype=np.int8).view('u1')
        raw=np.concatenate((np.full((len(q),1),.001,dtype='<f2').view('u1'),q),axis=1).tobytes()
    tensors[name]=((c,r),kind,raw)
add('token_embd.weight',v,d)
for i in range(l):
    for n,r,c in [('attn_q',d,d),('attn_k',k,d),('attn_v',k,d),('attn_output',d,d),('ffn_gate',h,d),('ffn_down',d,h),('ffn_up',h,d)]:add(f'blk.{i}.{n}.weight',r,c,8 if n=='attn_v' else 2)
    for n in ['attn_norm','ffn_norm']:add(f'blk.{i}.{n}.weight',d)
add('output_norm.weight',d);add('output.weight',v,d)
with tempfile.TemporaryDirectory() as td:
    p=Path(td);fixture=p/'fixture.gguf';model=p/'model.cgq';tok=p/'tokenizer.bin'
    header=b'GGUF'+u(3)+struct.pack('<QQ',len(tensors),len(meta))
    header+=b''.join(st(n)+val(x) for n,x in meta.items())
    data=b''
    for n,(dims,kind,raw) in tensors.items():
        header+=st(n)+u(len(dims))+struct.pack('<'+'Q'*len(dims),*dims)+u(kind)+struct.pack('<Q',len(data))
        data+=raw+b'\0'*((-len(raw))%32)
    fixture.write_bytes(header+b'\0'*((-len(header))%32)+data)
    g=GGUF(fixture);first=tensors['token_embd.weight'][2];q=np.frombuffer(first,dtype='u1').reshape(-1,18)
    ref=np.concatenate((q[:,2:]&15,q[:,2:]>>4),axis=1).astype('f4')-8
    ref=(ref*np.float16(.01).astype('f4')).reshape(v,d)
    assert np.array_equal(g.rows('token_embd.weight',0,v),ref)
    # Q6_K independent scalar index validation, random bytes with positive scale.
    block=rng.integers(0,256,210,dtype='u1');block[208:210]=np.array([.01],dtype='<f2').view('u1')
    fake=object.__new__(GGUF);fake.tensors={'q':((256,1),14,0,210)};fake.base=0;fake.mm=block
    expected=[]
    for j in range(256):
        half,jj=divmod(j,128);group,col=divmod(jj,32)
        low=int(block[half*64+(group%2)*32+col]);high=int(block[128+half*32+col])
        quant=((low>>(4*(group//2)))&15)|(((high>>(2*group))&3)<<4)
        scale=int(block[192+j//16]);scale=scale-256 if scale>=128 else scale
        expected.append((quant-32)*scale*float(np.float16(.01)))
    np.testing.assert_allclose(fake.rows('q',0,1).ravel(),expected,rtol=1e-6)
    convert(fixture,model,tok,128)
    assert model.read_bytes()[:8]==b'CGQ03101'
    exe=p/'test'
    subprocess.run(['g++','-std=c++14','-O2','-Isrc','-mavx2','-mfma','-pthread','src/tiny_llm.cpp','src/tiny_llm_avx2.cpp','src/tiny_llm_quant.cpp','src/quantized_avx2.cpp','tests/advanced_test.cpp','-o',str(exe)],cwd=root,check=True)
    result=subprocess.run([str(exe),str(model),str(tok)],text=True,capture_output=True,check=True)
    assert result.stdout.count('GPU top validation PASS')==4
    assert 'CGQ03101' in result.stdout
    print('PASS: GGUF importer, Q4_0 and Q6_K independent decoding, CGQ03101, CPU and mocked batch GPU')
    fixture.write_bytes(fixture.read_bytes()[:-100])
    try: GGUF(fixture)
    except ValueError: pass
    else: raise AssertionError('truncated GGUF accepted')
