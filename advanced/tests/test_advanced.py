import numpy as np, struct, tempfile, subprocess, sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as td:
    p=Path(td)
    exe=p/'test'
    subprocess.run(['g++','-std=c++14','-O2','-Wall','-Wextra','-Isrc','-mavx2','-mfma','-pthread','src/tiny_llm.cpp','src/tiny_llm_avx2.cpp','src/tiny_llm_quant.cpp','src/quantized_avx2.cpp','tests/advanced_test.cpp','-o',str(exe)],cwd=root,check=True)
    for tied in (True,False):
        d,h,l,heads,kv,v,seq=64,96,2,4,2,259,128;k=d//heads*kv
        n=v*d+2*l*d+2*l*d*d+2*l*k*d+3*l*h*d+d+seq*(d//heads)+(0 if tied else v*d)
        w=np.random.default_rng(42).normal(0,.05,n).astype('<f4')
        an=v*d;fn=an+l*d+2*l*d*d+2*l*k*d;norm=fn+l*d+3*l*h*d
        for offset,num in [(an,l*d),(fn,l*d),(norm,d)]:w[offset:offset+num]=1
        src=p/'fixture.bin';src.write_bytes(struct.pack('<7i',d,h,l,heads,kv,v if tied else -v,seq)+w.tobytes())
        tok=p/'tokenizer.bin'
        with tok.open('wb') as f:
            f.write(struct.pack('<I',16))
            for i in range(v):
                s=(['<unk>','<s>','</s>'][i].encode() if i<3 else bytes([i-3]))
                f.write(struct.pack('<fI',float(i),len(s))+s)
        cgq=p/'model.cgq'
        subprocess.run([sys.executable,str(root/'prepare_model.py'),'--input',str(src),'--output',str(cgq),'--context','128'],check=True)
        result=subprocess.run([str(exe),str(cgq),str(tok)],text=True,capture_output=True,check=True)
        print('Tied' if tied else 'Untied',result.stdout[-300:])
        assert result.stdout.count('GPU top validation PASS')==4
        assert 'offloaded layers 1/2' in result.stdout
