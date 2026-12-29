# ConsoleGrid 0.15.0: weight-only INT8 MLP preview

Model: 64 normalized pixels -> 1024 dense ReLU -> 1024 dense ReLU -> 10
logits, 1,126,410 trainable parameters. CI trains on 1,437 samples,
tests on 360 held-out, split seed 42. A/B uses identical trained
model and inputs, comparing blocked FP32 against signed INT8 hidden
matrices, symmetric per-output-channel scales, FP32 biases/activations
and accumulation. The ten-output final layer remains FP32 for both.
No native integer dot product, FP16, or INT8 TOPS claim.
INT8 values are unpacked in HLSL and scaled after each FP32 dot product.
The independent reference dequantizes the weight matrices first.
Validation compares each GPU precision against its own FP32 reference,
all logits (atol=0.001, rtol=0.0001) and exact argmax. Separately report
quantization error and held-out classification accuracy vs unquantized.
The hybrid route may use INT8 only when all reference class predictions
match the FP32 baseline on the tested dataset; not a general guarantee.

Weight storage: FP32 4,505,640 bytes vs mixed 1,171,496 bytes (including
scales, biases and the final FP32 layer). The A/B experiment uploads
and keeps **both** representations; not a measured reduction in total
app memory, and not a reduction in this session's cold upload.
Reusable bounded dense-layer NumPy reference is included; GPU supports
only this fixed architecture, not arbitrary models or LLMs.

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
5,760 images are 360 held-out images repeated 16 times. They are not
independent additional accuracy samples.

Full-logit A/B is followed by compact class-ID hybrid calibration at
5/10/20/30/40/50/60/75% Xbox, two warm trials per split, then fresh measured trials.
Mac classification and logits baselines measured before/after. One byte
per remote class ID from Xbox CPU argmax, not logits; this does not
reduce GPU readback. Warm timing includes transport and output
allocation, but excludes upload, calibration and verification.
Recommend Mac-only if measured hybrid is slower. Repeated sessions needed.
Resident dataset benchmark; unseen inputs and LLM not tested.

Protocol: CGI5 pairing; setup rows <=8192, rounds <=64, initial dataset flag (1), uint32 each;
1126410 float32 parameters, 282624 uint32 packed words, rows*64 FP32 pixels.
Word offsets: hidden 1 INT8 bytes at 0, FP32 scale 16384, bias 17408;
hidden 2 bytes at 18432, scale 280576, bias 281600. Output layer uses FP32
weights at float offset 1116160, biases 1126400. IRD1 + setup us;
request first,n,flags where bit0 selects mixed INT8, bit1 compact classes;
INF5 or CLS5 + first,n + three uint64 timings + n*40 or n bytes;
PASS/FAIL. Little endian, trusted local LAN, no encryption.
60s watchdog, 15s GPU fence, 192 MiB reported spare budget guard.
Incompatible with CGI4 and earlier. Streaming API described in STREAM-INFERENCE.md. CI trains and tests on Ubuntu then packages
the exact same tested JSON on Windows. Local training and tests passed;
hardware test pending.
