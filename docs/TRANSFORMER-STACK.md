# Resident synthetic decoder stack — v0.18.0
Install matching APPX and extract all Mac helpers. Reuse saved pairing:
```bash
python3 transformer_stack.py
```
On Xbox choose **Run resident Transformer stack** with code blank.
Default four distinct FP32 pre-norm blocks, 656,384 synthetic parameters, D=128,
four 32-wide attention heads, FF=256, context 128. Optionally select 1–8 blocks
using --layers N (eight blocks = 1,312,768 weights).
If app data was cleared or Mac IP changed, use --bind <Mac private IPv4> --pair,
enter the new address/code; trusted LAN only. Traffic is not encrypted.

A single request submits 8 dispatches per layer in one GPU command list; UAV
barriers order stages. Shared scratch intermediates are reused between layers,
while the distinct weights and K/V cache for each layer stay on GPU during
the authenticated session. Offset zero resets all logical contexts. Input
and final hidden state only cross the network after initial setup.
The full output is compared with NumPy recomputation of the entire prefix,
including a full 128-token boundary, chunk appends, decode and reset.
Per-request measurements exclude validation; setup reported separately.
No trained weights, vocabulary, logits, tokenizer, GQA, quantization,
generation or LLM throughput measurement. Hardware behavior requires validation.
