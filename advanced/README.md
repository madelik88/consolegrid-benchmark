# ConsoleGrid Advanced — v0.32.0 (experimental)

An open-source C++/CX, Direct3D 12 and HLSL research prototype for running quantized language-model inference on a retail Xbox Series X in Developer Mode. It measures **what actually runs**, rather than assuming that the theoretical hardware throughput is available to UWP apps.

## Results on real hardware

One measured run on Xbox Series X using the optimized x64 Profile build, with the Visual Studio remote debugger attached. TinyLlama 1.1B, W4A8 group32, 22 layers, context capacity 128; fixed English prompt, greedy generation, 63 timed decode forwards (64 generated tokens). Lower throughput is not a failure of GPU correctness.

| Path | v0.31 decode (tokens/s) | v0.32 decode (tokens/s) | v0.32 validation |
|---|---:|---:|---|
| CPU, 8 workers | 14.172 | 13.800 | Reference |
| CPU + GPU classifier | 11.290 | 11.133 | Pass |
| CPU + GPU classifier and FFN-down | 9.199 | 9.113 | Pass |
| GPU all linear projections, batched QKV/gate-up | Skipped (software cap) | 2.952 | Pass |
| GPU fused FFN, batched QKV | Not available | Not timed | Full-logit mismatch |

The v0.32 all-projection path placed 155 matrices (616.562 MiB aligned) on GPU-visible resident buffers: all seven linear projections for each of the 22 layers plus the classifier. The attention, normalization, RoPE, residual operations and KV cache remain on CPU; **this is not full-GPU inference**. GPU top-1 matched the compact CPU reference on all 19 fixed validation positions, full-logit error was zero for the three accepted paths, and the generated token sequence was identical.

The fused FFN path matched top-1 at 19/19 positions but failed the existing full-logit tolerance (maximum relative L2 0.01457, maximum absolute 0.3473). It was stopped before timing. The CPU reference remained the fastest validated path. See [benchmark details](docs/BENCHMARK-v0.32.md).

## Build / run

1. On Mac or another computer with Python 3 and NumPy, obtain a compatible Llama-architecture GGUF model, e.g. TinyLlama 1.1B Q4_0. Only use models for which you have the appropriate license. Run `python3 import_gguf.py "/path/to/model.gguf"`.
2. Copy the generated `model.cgq` and matching `tokenizer.bin` into this directory. They are intentionally not distributed or tracked.
3. On Windows with Visual Studio 2022, the v143 C++ UWP workload and Windows SDK 10.0.22621.0, run `Compile-GPU-shaders.cmd` before opening the project. Verify that `group32_dynamic_sm6.cso`, `classifier_reduce_sm6.cso` and `ffn_pack_sm6.cso` exist. The included older .cso files belong to earlier benchmark kernels.
4. Open `ConsoleGrid.vcxproj`, select **Profile | x64 | Remote Machine**, configure your own Xbox Development Mode target, and rebuild/deploy. Use a valid development connection with the remote debugger attached; never change OS protection or memory limits to force a test.
5. On the console, run **Run Advanced inference (model.cgq)**. Leave the app in the foreground. Export `advanced32-debug-report.txt` from the app's LocalState in Xbox Device Portal. Partial progress is saved separately.

Italian instructions: [LEGGIMI.txt](LEGGIMI.txt). The advanced app is a separate, manually built project; the root v0.1 benchmark CI does not build it. No signed APPX is provided here.

## Portable regression tests and Mac baseline

From this directory, install NumPy and use a Linux x86-64 system with AVX2/FMA and g++ to run:

```sh
python3 tests/test_advanced.py
python3 tests/test_gguf.py
python3 tests/test_tiny_llm.py
```

These use synthetic fixtures and mocked GPU execution; they do not prove GPU correctness or throughput on Xbox. For an independent CPU baseline on Mac, use:

```sh
bash Build-Mac.sh
./consolegrid-mac model.cgq tokenizer.bin
```

The same compact model can be benchmarked on Mac, but distributed Mac–Xbox LLM inference has not been implemented.

## Limitations and roadmap

- Adaptive GPU residency uses app memory headroom and the DXGI local budget, with reserves and a maximum software cap of 1536 MiB. The compact model format cap of 2304 MiB does **not** guarantee it can run on a console. Normal app memory limits are different from the observed debugger-attached budget.
- The model importer supports a bounded subset of GGUF v3 with standard Llama dimensions; conversion requantizes the model and can change quality. It is not a general GGUF runtime or chat UI.
- **Next:** isolate FFN fused numerical mismatch; add GPU timestamps, move attention and KV cache to GPU, reduce host synchronization and compare a fully resident execution path with CPU.
- **Later:** benchmark 3B model compatibility and memory usage, and develop a verified distributed compute design. Neither is claimed as implemented today.

MIT-licensed source; see [LICENSE](LICENSE). Model weights have their own licenses. This is an unofficial research project, not affiliated with or endorsed by Microsoft or Xbox.
