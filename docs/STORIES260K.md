# ConsoleGrid v0.20.0 — first external pretrained model

Install the matching v0.20.0 Xbox APPX. Extract all Mac helpers.
Use your existing authenticated pairing on a trusted private LAN; traffic is
not encrypted.

On Mac in the extracted folder:

    python3 -m pip install sentencepiece
    python3 stories260k.py

Select **Run Stories260K pretrained model** on Xbox, leaving the code blank
if the pairing is already saved. The script downloads the original pretrained
model and SentencePiece tokenizer on the Mac before opening the listener.
Both downloads are pinned to the published SHA-256 values, restricted in size,
and the checkpoint must match a strict legacy little-endian binary layout.
No pickle/PyTorch execution is used. Alternatively place the two exact upstream
files under stories260k-model/ and add --no-download.

Optional Mac-only smoke test (no Xbox connection):
    python3 stories260k.py --local --steps 12

Alternate prompt:
    python3 stories260k.py --prompt "One day a little girl" --steps 24

Model credit: Andrej Karpathy, karpathy/tinyllamas (MIT), Stories260K.
https://huggingface.co/karpathy/tinyllamas/tree/main/stories260K
Binary layout and operations derived from the documented llama2.c format:
https://github.com/karpathy/llama2.c/blob/master/run.c

Specialized first external checkpoint: 260,032 parameters (shared embeddings),
five blocks, 64 model width, 172 feed-forward width, 8 query and 4 KV heads,
8-wide heads, adjacent-pair RoPE, RMSNorm epsilon 1e-5, 512-token vocabulary.
The GPU preview limits session context to 128 and fixed generation rounds to 32.
Mac performs tokenization, embeddings, final norm and logits/greedy sampling.
Xbox runs all five trained blocks, GQA with per-layer resident KV cache.
Every returned hidden state and logit is checked against full-prefix NumPy
recomputation, and greedy token IDs against independent cached Mac generation.

Portable unit tests use generated legacy-layout fixtures and a local protocol
mock, not actual pretrained weights or Xbox hardware. A distinct CI smoke job
attempts download and execution of actual pretrained weights on CPU. Check its
status separately. Windows build and shader compilation do not validate actual
GPU numerical correctness. First physical run is an experiment.

No arbitrary model import, Qwen, INT8/INT4, chat interface or acceleration
claim. Timings are for this model only; useful decode excludes initial
setup, pairing, verification, first token and post-EOS protocol requests.
