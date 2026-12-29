# Transformer operators v0.16.0 — experimental
This preview adds a separate Direct3D 12 compute path for four FP32 primitives:
RMSNorm (epsilon 1e-6, one normalization across heads × head dimension),
split-half RoPE (theta 10000, supplied integer positions 0–4096),
scaled dot-product causal attention (equal Q/K/V head counts, stable softmax,
explicit KV prefix), and SwiGLU (SiLU(gate) × up). The shaders use cs_5_1 and
reuse one D3D12 device, pipeline and bounded upload/default/readback buffers per
session. No proprietary Xbox SDK or unrestricted hardware access is required.
The application requires a sufficient reported memory budget and rejects a
software DXGI adapter. The console validation is pending.

## Run on a trusted private network

Install the signed x64 APPX as in INSTALLAZIONE.md. On the Mac, in the extracted
artifact directory, use Python 3 with NumPy installed:

    python3 transformer_benchmark.py --bind 192.168.0.79

Replace the address with your current Mac private IPv4 address if changed.
Enter the displayed one-time pairing code and Mac address on Xbox and select
**Run Transformer operators**. Leave the app in the foreground. The Mac accepts
a single connection, verifies the code and sends only bounded synthetic FP32
operands (no downloaded model). Pairing is not encryption; do not expose port
38421 to the public internet.

Six cases test the four operators, including causal prefill, a single query with
127 earlier KV positions, and multiple queries with an explicit prefix.
Each case has four fresh deterministic requests; the first is excluded from
the per-case timing medians. Every output element, including the first trial,
is compared to an independent NumPy implementation (rtol 3e-4, atol 5e-5).
The script prints the result and writes transformer-report.txt only after
successful validation and a completion marker. Timing separates GPU timestamps,
submit+wait, Xbox host and full remote round trip. The NumPy reference is
not an optimized model runtime and the report does not claim LLM acceleration.
A zero GPU timestamp indicates unavailable timing.

## Limitations
Maximum per request: 128 tokens including explicit prefix, 8 heads, 128 head
dimension, 32 requests/session. No persistent KV cache/append, grouped-query
attention, projections, residual block, tokenizer, weights loader, generation,
GGUF or Qwen support. No models are executed in this test. Only portable
reference/protocol and CI build tests can be run without a retail console.
Repeat independently to establish reproducibility. Future work: combine the
operators into a resident Transformer block, then incremental cache and model
loading.
