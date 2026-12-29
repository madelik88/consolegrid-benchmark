# ConsoleGrid 0.15.0 — streaming inference preview

The v0.14.0 retail Xbox Series X test measured 1.4090x warm hybrid speedup
for 5,760 repeated resident samples; 30% Xbox was the best split tested.
The INT8 kernel itself improved by 1.0198x. Neither result establishes LLM
acceleration, streaming speedup, or reproducibility across sessions.

## Install / test

Install v0.15.0 APPX. Open a terminal in the extracted ZIP on the Mac
with NumPy installed and run:

    python3 stream_benchmark.py --bind 192.168.0.79 --rows 5760 --trials 7

Enter the generated one-time code and choose Run digits AI inference on Xbox.
This benchmark sends fresh deterministic pixel perturbations (no accuracy
claim) on every remote invocation. Model weights stay resident. FP32
is used for matched local and remote comparisons. It tests full logits on
a non-grid float32 input, validates all predictions, selects a split among
10/20/30/40/50/60/75/100% Xbox using two calibration batches each, then
measures on different batches, alternating selected and all-Xbox routes.
Mac classification baseline measured before and after. Warm wall includes
encoding, input transfer, GPU copy, inference, readback and output transfer,
but excludes validation, ACK, pairing, initial upload and calibration.
Select Mac-only if no measured improvement. This is not a continuous
adaptive scheduler; calibration is performed once per session.

Resident A/B remains available via digits_inference.py (new CGI5 helper)
with 5/10/20/30/40/50/60/75% calibration. Repeat both independently.

## Python API (Mac)

    import numpy as np
    from consolegrid import connect
    with connect("192.168.0.79", capacity=2048, requests=8) as engine:
        x = np.zeros((128,64), dtype=np.float32)
        classes, timing = engine.predict(x, remote_percent=40)
        logits, timing2 = engine.predict(x, remote_percent=100, compact=False)
        print(classes, timing)

The API accepts normalized [0,1] finite 64-element feature rows, supports
FP32 or optional weight-only INT8 (kernel=1) and returns class IDs or logits.
By default it validates against the matching local reference (not timed);
do not assume INT8 equivalence to FP32 for arbitrary new input. The mixed
route uses the same precision on both Mac and Xbox. Use remote_percent=0
for local-only calculation inside an established session. Requests serial,
max 64 per session, capacity at most 8192 rows. The console has a 60-second
absolute watchdog, 15-second GPU fence and 192 MiB reported spare budget
guard. No background service, HTTP endpoint, automatic reconnect or
encryption. Use a trusted private network, never expose to internet.

CGI5 pairing then 3 LE uint32 (capacity, max requests, initial data flag).
Upload both weight representations; upload initial dataset only if flag=1.
IRD1 setup ack with time. Request 3 LE uint32 (first,n,flags); bit 0 selects
INT8, bit 1 compact class output, bit 2 streams fresh input, bit 3 selects
exact byte input (0..16, divided by 16 on Xbox). For streaming first=0;
bit 3 requires bit 2. Arbitrary normalized input is transmitted as FP32;
no lossy conversion is performed by encode(). Resident requests cannot
follow streaming requests. INF5/CLS5 response retains v0.14 header format.
PASS acknowledges accepted outputs, not necessarily independently validated
when client disables validation. Zero request closes early; streaming
session ends with DONE. Initial input upload is skipped in streaming setup;
GPU buffer is initialized to zero. Streaming copy occurs before GPU
timestamp, included in submit/wait and overall wall. No GPU/network
overlap claim. Both model representations still occupy memory.

## Transformer roadmap

This is a fixed MLP service, not a general model loader or Qwen backend.
An independent small FP32 NumPy operator reference (transformer_reference.py)
implements RMSNorm, split-half RoPE, equal-head causal attention with explicit
KV prefix, and SwiGLU. Unit tests cover causality and prefix/decode equivalence.
These are local reference functions, not Xbox operators.

Next milestones: rectangular projections with shape metadata, embedding
lookup, RMSNorm, RoPE, causal attention and KV cache, gated MLP, tokenizer,
quantized tensor format, then validated prefill/decode against a reference
for a specific small Transformer. A local orchestration layer could invoke
these capabilities as tools; neither ChatGPT integration nor token/s
performance is implemented. Keep memory within actual UWP budget; benchmark
streaming, cold setup and warm compute separately.
