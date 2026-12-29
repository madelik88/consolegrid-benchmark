# Xbox Series X experimental measurements — v0.31 vs v0.32

## Setup and method

- Retail Xbox Series X in Developer Mode; remote debugger attached; optimized Profile x64 builds.
- Model: TinyLlama 1.1B (1,100.048 million parameters), W4A8 group32 in CGQ03101; 22 layers, hidden 2048, FFN 5632, vocabulary 32000, context capacity 128.
- Packed weights, scales and norms: 655.977 MiB. KV cache: 5.500 MiB.
- Fixed English prompt; greedy inference; 63 timed decode forwards, 64 generated tokens. Model loading is excluded from decode throughput. GPU modes also test 19 fixed validation positions.
- These are individual observed runs, not multi-run medians or guaranteed performance. The source reports are summarized below; no personal paths, IPs, pairing codes or device credentials are published.

## Results

| Configuration | v0.31 decode tok/s | v0.32 prefill tok/s | v0.32 decode tok/s | v0.32 decode ms |
|---|---:|---:|---:|---:|
| CPU 1 worker | 5.722 | 5.849 | 5.340 | 11796.854 |
| CPU 2 workers | 7.528 | 7.093 | 6.986 | 9018.143 |
| CPU 4 workers | 12.423 | 11.829 | 11.550 | 5454.687 |
| CPU 8 workers | 14.172 | 14.164 | 13.800 | 4565.334 |
| GPU classifier | 11.290 | 11.236 | 11.133 | 5658.606 |
| GPU classifier + FFN-down | 9.199 | 9.153 | 9.113 | 6913.423 |
| GPU all linear projections | Not timed | 2.962 | 2.952 | 21341.011 |
| GPU fused FFN | Not available | Not timed | Not timed | Not timed |

| v0.32 GPU configuration | Aligned resident weights (MiB) | Selected matrices | Top-1 comparison | Max relative L2 | Inference submissions | GPU dispatch/upload/readback wall (ms) |
|---|---:|---:|---|---:|---:|---:|
| Classifier | 39.062 | 1 | 19/19 | 0 | 74 | 1534.545 |
| Classifier + FFN-down | 190.312 | 23 | 19/19 | 0 | 1702 | 4167.269 |
| All linear projections | 616.562 | 155 | 19/19 | 0 | 6586 | 24646.583 |
| Fused FFN | 616.562 | 155 | 19/19 | 0.01457 (fail) | Not timed | Not timed |

Submission totals and GPU wall time include prefill and decode. They are not isolated shader timings. The fused FFN max absolute logit difference was 0.3473. All three accepted configurations generated identical token IDs to the compact CPU reference. Agreement is within this implementation, not a validation against the original floating-point model.

| Memory | v0.31 | v0.32 |
|---|---:|---:|
| Reported app limit (debugger attached) | 3168 MiB | 3168 MiB |
| Expected normal limit (reported, not measured in this run) | 1024 MiB | 1024 MiB |
| Peak observed application memory | 933.855 MiB | 1371.105 MiB |
| Available adaptive GPU cap (all projections) | 192 MiB software cap | 939.534 MiB |

Peak app memory is sampled, not an exact allocator peak. The v0.32 resident linear projections do not include token embeddings (CPU). These results demonstrate functional offload, not a GPU speedup. Host synchronization and the GPU kernel implementation both merit investigation; the measurements do not separate the two costs.
