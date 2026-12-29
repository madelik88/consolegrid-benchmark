import unittest
import numpy as np
from transformer_reference import rms_norm,rotary,causal_attention,swiglu

class TransformerReferenceTests(unittest.TestCase):
    def test_rms(self):
        x=np.array([[3,4]],'f4')
        np.testing.assert_allclose(rms_norm(x,np.ones(2,'f4')),x/np.sqrt(12.5+1e-6),rtol=1e-6)
    def test_rope(self):
        x=np.arange(24,dtype='f4').reshape(3,2,4)
        y=rotary(x,np.arange(3))
        np.testing.assert_array_equal(y[0],x[0])
        np.testing.assert_allclose(np.sum(y*y,axis=-1),np.sum(x*x,axis=-1),rtol=1e-6)
    def test_attention_prefix(self):
        rng=np.random.default_rng(42)
        q,k,v=(rng.normal(size=(5,2,4)).astype('f4') for _ in range(3))
        a=causal_attention(q,k,v)
        np.testing.assert_allclose(a[0],v[0],rtol=1e-6)
        np.testing.assert_allclose(a[:3],causal_attention(q[:3],k[:3],v[:3]),atol=1e-6)
        np.testing.assert_allclose(a[4:],causal_attention(q[4:],k,v,4),atol=1e-6)
        with self.assertRaises(ValueError):causal_attention(q,k,v,1)
    def test_swiglu(self):
        np.testing.assert_allclose(swiglu(np.array([0,1]),np.array([2,3])),[0,3/(1+np.exp(-1))],rtol=1e-6)

if __name__=='__main__':unittest.main()
