# ConsoleGrid 0.13.0: trained digits inference A/B preview

The same architecture as v0.12: 64 normalized pixels -> 512 dense ReLU
-> 512 dense ReLU -> 10 raw logits. 301,066 FP32 trained parameters.
Train on 1,437 samples, test on 360 held-out, split seed 42. CI retrains the
model and packages those exact tested weights; both A/B kernels use the same
weights and inputs within one session.

Dataset: E. Alpaydin and C. Kaynak (1998), Optical Recognition of Handwritten
Digits, UCI, https://doi.org/10.24432/C50P49, CC BY 4.0
(https://creativecommons.org/licenses/by/4.0/). The 1,797-image subset
distributed by sklearn load_digits; pixels normalized /16.
Project source MIT, dataset derivatives CC BY 4.0.

## Mac

In the extracted ZIP with NumPy installed:
```bash
python3 digits_inference.py --bind 192.168.0.79 --copies 16 --trials 7
```
Choose Run digits AI inference on Xbox and enter the generated code.
The 5,760 images are 360 held-out images repeated 16 times, not additional
independent accuracy samples.

A/B: tiled 16x16 baseline vs register-blocked 32x32 / K16 / 4x4 outputs per
lane in the first two layers. The ten-output third layer stays unchanged.
Each returns full FP32 logits and must pass allclose (atol=0.001, rtol=0.0001)
and exact argmax. Both kernels share model, input, and resident buffers.
A/B selection uses median GPU timestamps if available, otherwise wall time.
Compact mode sends only one uint8 predicted class per image after Xbox CPU
argmax over GPU readback; it does not reduce GPU readback or provide logits.
It is appropriate for classification, not a generic LLM output format.
Calibrate 5/10/20/30% Xbox splits with two warm trials each, then measure the
fastest tested nonzero split with fresh trials. Recommend Mac-only when the
measured hybrid classification median does not beat the Mac classification
baseline. This is a benchmark-based recommendation, not an automatic production
router, and neither a speedup nor reproducibility is assumed.
Compare against NumPy FP32 on Mac with matching output type and repeated
before/after medians. Warm measurements include transport, output allocation
and compact argmax; exclude pairing, upload, calibration and verification.
One-time setup and first requests separately reported. All results checked.
Only a resident dataset is measured; unseen-input streaming and LLM not tested.

Protocol: CGI3 pairing, setup uint32 rows 1..8192, rounds 1..32,
301066 float32 weights and rows*64 float32 pixels; IRD1 + uint64 setup us.
Request first,n,flags (uint32 each). Bit 0 selects blocked layers, bit 1
selects compact classes. Reply INF3 (full logits) or CLS3 (classes), first,n,
three uint64 timings, then n*40 bytes FP32 logits or n bytes uint8 class IDs,
then PASS/FAIL. Little endian, trusted local network only, no encryption.
60s watchdog, 15s GPU fence. Incompatible with CGI2.
CI trains using train_digits.py and tests on Ubuntu, then sends tested model
JSON to Windows packaging job. Manual builds need to generate that JSON first.
Hardware performance remains untested until console experiment.
