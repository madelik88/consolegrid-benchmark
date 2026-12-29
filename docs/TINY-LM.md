# ConsoleGrid Mac v0.19.0 preview — trained toy language model

**Keep the installed Xbox app v0.18.0.** No new APPX is necessary; the existing
resident Transformer stack protocol accepts arbitrary bounded FP32 weights.
This Mac-only preview adds a tokenizer, trained weights, vocabulary projection
and greedy next-token generation. It is not a general LLM or Qwen loader.

Extract all files together. Open Terminal in the extracted folder and run:

    python3 tiny_lm.py

Use the existing Xbox button **Run resident Transformer stack**. Saved pairing
is reused; leave the code blank. Xbox UI still describes the old synthetic
benchmark because the APPX is unchanged. The Mac report identifies trained
weights and validates actual generated tokens. If pairing was reset, run with
--bind YOUR_PRIVATE_MAC_IP --pair and enter the newly generated code.
Use only a trusted private LAN; the authenticated traffic is not encrypted.

Other examples:

    python3 tiny_lm.py --prompt "il chimico"
    python3 tiny_lm.py --local

The latter is Mac-only and does not connect to Xbox. NumPy is required.
The included model is trained locally with NumPy on 28 original toy Italian
sentences about laboratory work (4 additional held-out examples). The corpus
is deliberately small, and the 47.2% held-out next-token accuracy is not
evidence of general language ability. 348,032 parameters, of which 328,192
are in the two Xbox blocks. Token vocabulary has 77 entries including three
special tokens. No third-party vocabulary, weights, dataset or model download.

Mac runs tokenization, embeddings, final norm and output head; Xbox runs the
two trained blocks with resident KV caches. Every returned hidden state and
logit is independently verified against a full-prefix NumPy reference.
Greedy tokens must also match a separate cached Mac run. Protocol has 1–32
fixed rounds, maximum 128 context positions. Rounds after EOS are validation
only, excluded from displayed text and useful decode rate. GPU-only timing
and end-to-end remote timings are separate; verification and pairing are
excluded from remote timings; setup is reported separately.
No physical-console speedup or general LLM support established.

Reproduce the weights: python3 train_tiny_lm.py (NumPy only).
Run protocol mock tests: python3 -m unittest test_tiny_lm
The peer in these tests is local NumPy, not an Xbox.
