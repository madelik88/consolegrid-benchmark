# Resident synthetic decoder block — v0.17.0
Install matching APPX over v0.16.1 and extract all Mac helpers from the new ZIP.
Use the same saved pairing:
```bash
python3 transformer_block.py
```
On Xbox select **Run resident Transformer block** with the pairing code blank.
If reinstall cleared Xbox data or Mac IP changed, use --bind <Mac private IPv4> --pair and enter the new code, on a trusted LAN only.

Fixed architecture (not Qwen): width 128, four equal attention heads of width 32,
FF 256, one FP32 pre-norm decoder block, no bias. 164,096 deterministic synthetic parameters.
Eight dispatches per request: RMSNorm, QKV, RoPE, causal attention,
output projection/residual, RMSNorm, fused gate/up SwiGLU, down projection/residual.
The GPU retains weights and KV cache for a single authenticated session.
Append must match cached length; offset zero resets logical context.
Maximum context 64 tokens, 32 requests; input/output vectors only after setup.
GPU cache never read back; final hidden states compared against a NumPy reference
which also recomputes the complete prefix independently.
Tests include prefill, single-token append, chunk append, full context, reset.
No external trained weights, vocabulary, logits, tokenizer, GQA, quantization,
token generation or model-loading support. No claimed LLM speedup.
Per-request timings exclude validation; weight setup separately reported.
Pairing does not encrypt payloads. Do not send sensitive inputs or expose the port.
