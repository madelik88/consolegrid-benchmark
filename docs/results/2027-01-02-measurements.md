# ConsoleGrid measurement extracts — 2027-01-02

Selected technical lines from local experiment logs. These are not raw logs: exact duplicates, repeated lines, generated text, token IDs, network/session data, timestamps, paths and device identifiers are intentionally excluded. Reports can include failures and experimental-only timings. Filenames are source labels, not guaranteed software versions; use report headers. A PASS applies only to its own test. See [research summary](2027-01-02.md).

## advanced-debug-partial.txt

Checkpoint only; do not treat as completed.

```text
ConsoleGrid Advanced v0.30.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.824 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03001 | 109.530 M parameters | 12 layers; hidden 768; FFN 2048; vocab 32000; context 256
Packed weights + scales + norms: 65.347 MiB; KV cache 18.000 MiB
CPU compact group32 workers 1
Prefill: 57.602 tok/s; 190.966 ms
Decode: 54.889 tok/s; 1147.761 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 95.959 tok/s; 114.632 ms
Decode: 91.110 tok/s; 691.475 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 143.743 tok/s; 76.526 ms
Decode: 133.876 tok/s; 470.585 ms; 63 forwards; 64 generated tokens
Best CPU workers 4; 133.876 tok/s
Prefill: 128.796 tok/s; 85.406 ms
Decode: 120.857 tok/s; 521.276 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 50.356 tok/s; 218.446 ms
Decode: 48.921 tok/s; 1287.785 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 133.876 tok/s
```

## advanced-debug-report.txt

```text
ConsoleGrid Advanced v0.30.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.824 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03001 | 109.530 M parameters | 12 layers; hidden 768; FFN 2048; vocab 32000; context 256
Packed weights + scales + norms: 65.347 MiB; KV cache 18.000 MiB
CPU compact group32 workers 1
Prefill: 57.602 tok/s; 190.966 ms
Decode: 54.889 tok/s; 1147.761 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 95.959 tok/s; 114.632 ms
Decode: 91.110 tok/s; 691.475 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 143.743 tok/s; 76.526 ms
Decode: 133.876 tok/s; 470.585 ms; 63 forwards; 64 generated tokens
Best CPU workers 4; 133.876 tok/s
Prefill: 128.796 tok/s; 85.406 ms
Decode: 120.857 tok/s; 521.276 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 50.356 tok/s; 218.446 ms
Decode: 48.921 tok/s; 1287.785 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 133.876 tok/s
Peak observed app usage (sampled between tokens): 163.535 MiB
After inference and release: debugger attached; usage 76.023 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced-normal-partial.txt

Checkpoint only; do not treat as completed.

```text
ConsoleGrid Advanced v0.30.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before model loading: debugger not attached; usage 27.840 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
CGQ03001 | 109.530 M parameters | 12 layers; hidden 768; FFN 2048; vocab 32000; context 256
Packed weights + scales + norms: 65.347 MiB; KV cache 18.000 MiB
CPU compact group32 workers 1
Prefill: 58.166 tok/s; 189.113 ms
Decode: 56.409 tok/s; 1116.841 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 95.932 tok/s; 114.665 ms
Decode: 92.464 tok/s; 681.347 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 143.168 tok/s; 76.833 ms
Decode: 132.645 tok/s; 474.952 ms; 63 forwards; 64 generated tokens
Best CPU workers 4; 132.645 tok/s
Prefill: 126.235 tok/s; 87.139 ms
Decode: 120.463 tok/s; 522.981 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 50.662 tok/s; 217.127 ms
Decode: 48.729 tok/s; 1292.870 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 132.645 tok/s
```

## advanced-normal-report.txt

```text
ConsoleGrid Advanced v0.30.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before model loading: debugger not attached; usage 27.840 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
CGQ03001 | 109.530 M parameters | 12 layers; hidden 768; FFN 2048; vocab 32000; context 256
Packed weights + scales + norms: 65.347 MiB; KV cache 18.000 MiB
CPU compact group32 workers 1
Prefill: 58.166 tok/s; 189.113 ms
Decode: 56.409 tok/s; 1116.841 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 95.932 tok/s; 114.665 ms
Decode: 92.464 tok/s; 681.347 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 143.168 tok/s; 76.833 ms
Decode: 132.645 tok/s; 474.952 ms; 63 forwards; 64 generated tokens
Best CPU workers 4; 132.645 tok/s
Prefill: 126.235 tok/s; 87.139 ms
Decode: 120.463 tok/s; 522.981 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 50.662 tok/s; 217.127 ms
Decode: 48.729 tok/s; 1292.870 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 132.645 tok/s
Peak observed app usage (sampled between tokens): 162.398 MiB
After inference and release: debugger not attached; usage 74.957 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## advanced31-debug-report.txt

```text
ConsoleGrid Advanced v0.31.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.883 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 4.516 tok/s; 2435.784 ms
Decode: 5.722 tok/s; 11010.405 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.665 tok/s; 1435.019 ms
Decode: 7.528 tok/s; 8368.667 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 12.666 tok/s; 868.486 ms
Decode: 12.423 tok/s; 5071.189 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 14.380 tok/s; 764.950 ms
Decode: 14.172 tok/s; 4445.259 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 14.172 tok/s
Prefill: 11.251 tok/s; 977.676 ms
Decode: 11.290 tok/s; 5580.066 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 9.203 tok/s; 1195.318 ms
Decode: 9.199 tok/s; 6848.638 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 14.172 tok/s
Peak observed app usage (sampled between tokens): 933.855 MiB
After inference and release: debugger attached; usage 234.715 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced32-debug-report.txt

```text
ConsoleGrid Advanced v0.32.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 29.105 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.849 tok/s; 1880.594 ms
Decode: 5.340 tok/s; 11796.854 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.093 tok/s; 1550.814 ms
Decode: 6.986 tok/s; 9018.143 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.829 tok/s; 929.888 ms
Decode: 11.550 tok/s; 5454.687 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 14.164 tok/s; 776.596 ms
Decode: 13.800 tok/s; 4565.334 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.800 tok/s
Prefill: 11.236 tok/s; 978.998 ms
Decode: 11.133 tok/s; 5658.606 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to compact CPU: YES
Prefill: 9.153 tok/s; 1201.808 ms
Decode: 9.113 tok/s; 6913.423 ms; 63 forwards; 64 generated tokens
Prefill: 2.962 tok/s; 3713.250 ms
Decode: 2.952 tok/s; 21341.011 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.800 tok/s
Peak observed app usage (sampled between tokens): 1371.105 MiB
After inference and release: debugger attached; usage 293.230 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced33-debug-report.txt

```text
ConsoleGrid Advanced v0.33.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.844 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.130 tok/s; 2144.260 ms
Decode: 5.324 tok/s; 11833.272 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.208 tok/s; 1526.040 ms
Decode: 7.047 tok/s; 8939.607 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.619 tok/s; 946.720 ms
Decode: 11.400 tok/s; 5526.339 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.869 tok/s; 793.136 ms
Decode: 13.379 tok/s; 4708.975 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.379 tok/s
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.541 MiB
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 2.579 tok/s; 19 submissions
Prefill: 2.576 tok/s; 4269.841 ms
Decode: 2.560 tok/s; 24613.838 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Fastest validated configuration: CPU only; 13.379 tok/s
Peak observed app usage (sampled between tokens): 1401.535 MiB
After inference and release: debugger attached; usage 296.242 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced34-debug-report.txt

```text
ConsoleGrid Advanced v0.34.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.844 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.969 tok/s; 1842.930 ms
Decode: 5.807 tok/s; 10849.619 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.055 tok/s; 1559.226 ms
Decode: 6.853 tok/s; 9193.280 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.689 tok/s; 941.032 ms
Decode: 11.464 tok/s; 5495.362 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.696 tok/s; 803.148 ms
Decode: 13.423 tok/s; 4693.507 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.423 tok/s
Configuration: v0.33 serial GEMV baseline
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.561 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 401 dispatches; total 389.376 ms; wall incl. recording/wait 391.544 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 2.572 tok/s; 19 submissions
Prefill: 2.567 tok/s; 4285.452 ms
Decode: 2.551 tok/s; 24700.907 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.34 tiled ordered GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.549 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 401 dispatches; total 74.215 ms; wall incl. recording/wait 80.387 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 13.382 tok/s; 19 submissions
Prefill: 13.422 tok/s; 819.538 ms
Decode: 12.897 tok/s; 4884.916 ms; 63 forwards; 64 generated tokens
Configuration: v0.34 tiled + fused pack + AVX2-style attention
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.545 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 66.346 ms; wall incl. recording/wait 69.718 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 14.849 tok/s; 19 submissions
Prefill: 14.903 tok/s; 738.108 ms
Decode: 14.229 tok/s; 4427.524 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.423 tok/s
Peak observed app usage (sampled between tokens): 1435.930 MiB
After inference and release: debugger attached; usage 299.160 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced35-debug-report.txt

```text
ConsoleGrid Advanced v0.35.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 29.039 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.897 tok/s; 1865.344 ms
Decode: 5.498 tok/s; 11458.335 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.011 tok/s; 1568.880 ms
Decode: 6.873 tok/s; 9165.920 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.365 tok/s; 967.902 ms
Decode: 11.376 tok/s; 5537.916 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.726 tok/s; 801.380 ms
Decode: 13.358 tok/s; 4716.450 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.358 tok/s
Configuration: v0.34 tiled + fused pack + AVX2-style attention
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.561 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 66.517 ms; wall incl. recording/wait 67.800 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 14.817 tok/s; 19 submissions
Prefill: 14.875 tok/s; 739.497 ms
Decode: 14.200 tok/s; 4436.673 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.35 parallel RMS + ordered GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.534 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 25.636 ms; wall incl. recording/wait 26.480 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 37.069 tok/s; 19 submissions
Prefill: 37.995 tok/s; 289.509 ms
Decode: 33.631 tok/s; 1873.293 ms; 63 forwards; 64 generated tokens
Configuration: v0.35 parallel RMS + tree GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.506 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 22.516 ms; wall incl. recording/wait 23.463 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 41.777 tok/s; 19 submissions
Prefill: 42.991 tok/s; 255.869 ms
Decode: 37.525 tok/s; 1678.900 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.358 tok/s
Peak observed app usage (sampled between tokens): 1425.719 MiB
After inference and release: debugger attached; usage 298.184 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced36-debug-report.txt

```text
ConsoleGrid Advanced v0.36.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 29.000 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.883 tok/s; 1869.760 ms
Decode: 5.572 tok/s; 11305.584 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.114 tok/s; 1546.221 ms
Decode: 6.901 tok/s; 9129.684 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.786 tok/s; 933.296 ms
Decode: 11.471 tok/s; 5491.995 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.702 tok/s; 802.801 ms
Decode: 13.459 tok/s; 4680.717 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.459 tok/s
Configuration: v0.35 parallel RMS + tree GEMV
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.561 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 22.503 ms; wall incl. recording/wait 25.632 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 42.629 tok/s; 19 submissions
Prefill: 42.840 tok/s; 256.767 ms
Decode: 37.597 tok/s; 1675.677 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.36 wave GEMV 4 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.530 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 25.295 ms; wall incl. recording/wait 28.490 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 37.658 tok/s; 19 submissions
Prefill: 38.062 tok/s; 289.000 ms
Decode: 34.164 tok/s; 1844.055 ms; 63 forwards; 64 generated tokens
Configuration: v0.36 wave GEMV 8 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.526 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 30.003 ms; wall incl. recording/wait 31.185 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 32.137 tok/s; 19 submissions
Prefill: 32.508 tok/s; 338.377 ms
Decode: 29.390 tok/s; 2143.621 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.459 tok/s
Peak observed app usage (sampled between tokens): 1428.836 MiB
After inference and release: debugger attached; usage 298.832 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced37-debug-report.txt

```text
ConsoleGrid Advanced v0.37.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.973 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.828 tok/s; 1887.470 ms
Decode: 5.501 tok/s; 11452.312 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.223 tok/s; 1522.849 ms
Decode: 7.134 tok/s; 8831.320 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.816 tok/s; 930.908 ms
Decode: 11.510 tok/s; 5473.589 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.543 tok/s; 812.211 ms
Decode: 13.513 tok/s; 4662.259 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.513 tok/s
Configuration: v0.35 parallel RMS + tree GEMV
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.561 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 22.574 ms; wall incl. recording/wait 24.597 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 41.022 tok/s; 19 submissions
Prefill: 42.732 tok/s; 257.420 ms
Decode: 37.787 tok/s; 1667.258 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.37 fused residual + bitwise tree GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.530 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 290 dispatches; total 26.664 ms; wall incl. recording/wait 29.331 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 36.155 tok/s; 19 submissions
Prefill: 36.464 tok/s; 301.665 ms
Decode: 32.659 tok/s; 1929.035 ms; 63 forwards; 64 generated tokens
Configuration: v0.37 fused residual + bitwise tree GEMV + FP64 RMS
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.498 MiB
Fastest validated configuration: CPU only; 13.513 tok/s
Peak observed app usage (sampled between tokens): 1430.414 MiB
After inference and release: debugger attached; usage 293.973 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced38-debug-report-2.txt

```text
ConsoleGrid Advanced v0.38.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.875 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.980 tok/s; 1839.603 ms
Decode: 5.670 tok/s; 11112.064 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.043 tok/s; 1561.835 ms
Decode: 6.996 tok/s; 9005.323 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.784 tok/s; 933.500 ms
Decode: 11.538 tok/s; 5460.239 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.939 tok/s; 789.157 ms
Decode: 13.599 tok/s; 4632.769 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.599 tok/s
Fastest validated configuration: CPU only; 13.599 tok/s
Peak observed app usage (sampled between tokens): 703.895 MiB
After inference and release: debugger attached; usage 39.309 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced38-debug-report-3.txt

```text
ConsoleGrid Advanced v0.38.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.844 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 6.196 tok/s; 1775.280 ms
Decode: 5.407 tok/s; 11652.603 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.052 tok/s; 1559.867 ms
Decode: 6.958 tok/s; 9054.307 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 11.723 tok/s; 938.308 ms
Decode: 11.484 tok/s; 5485.951 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.943 tok/s; 788.909 ms
Decode: 13.554 tok/s; 4648.205 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.554 tok/s
Configuration: v0.35 parallel RMS + tree GEMV
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.561 MiB
GEMV geometry: 4 rows/group; 16 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 22.973 ms; wall incl. recording/wait 45.510 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 42.582 tok/s; 19 submissions
Prefill: 42.866 tok/s; 256.611 ms
Decode: 37.602 tok/s; 1675.437 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.38 tile-major tree GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.530 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 19.890 ms; wall incl. recording/wait 20.986 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 47.252 tok/s; 19 submissions
Prefill: 48.363 tok/s; 227.446 ms
Decode: 41.635 tok/s; 1513.146 ms; 63 forwards; 64 generated tokens
Configuration: v0.38 row-major tree GEMV 2 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.526 MiB
GEMV geometry: 2 rows/group; 32 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 19.988 ms; wall incl. recording/wait 20.954 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 47.234 tok/s; 19 submissions
Prefill: 48.088 tok/s; 228.746 ms
Decode: 41.499 tok/s; 1518.122 ms; 63 forwards; 64 generated tokens
Configuration: v0.38 row-major tree GEMV 8 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.522 MiB
GEMV geometry: 8 rows/group; 8 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 28.058 ms; wall incl. recording/wait 29.702 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 34.635 tok/s; 19 submissions
Prefill: 35.395 tok/s; 310.779 ms
Decode: 31.615 tok/s; 1992.733 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.554 tok/s
Peak observed app usage (sampled between tokens): 1438.926 MiB
After inference and release: debugger attached; usage 298.812 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced38-debug-report.txt

```text
ConsoleGrid Advanced v0.38.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.031 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 4.984 tok/s; 2207.179 ms
Decode: 5.302 tok/s; 11882.568 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.781 tok/s; 1413.617 ms
Decode: 7.638 tok/s; 8248.621 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 12.043 tok/s; 913.388 ms
Decode: 11.831 tok/s; 5324.885 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 14.131 tok/s; 778.451 ms
Decode: 13.653 tok/s; 4614.306 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.653 tok/s
Fastest validated configuration: CPU only; 13.653 tok/s
Peak observed app usage (sampled between tokens): 703.754 MiB
After inference and release: debugger attached; usage 39.344 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## advanced39-debug-report-2.txt

```text
ConsoleGrid Advanced v0.39.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 29.113 MiB; current limit 5120.000 MiB; expected limit 5120 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 6.643 tok/s; 1655.832 ms
Decode: 6.656 tok/s; 9465.641 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 12.689 tok/s; 866.900 ms
Decode: 12.489 tok/s; 5044.406 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 13.860 tok/s; 793.638 ms
Decode: 13.637 tok/s; 4619.621 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 15.638 tok/s; 703.412 ms
Decode: 15.247 tok/s; 4131.998 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 15.247 tok/s
Configuration: v0.35 parallel RMS + tree GEMV
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 1536.000 MiB
GEMV geometry: 4 rows/group; 16 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 4.761 ms; wall incl. recording/wait 5.690 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 195.547 tok/s; 19 submissions
Prefill: 196.962 tok/s; 55.848 ms
Decode: 176.881 tok/s; 356.171 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.38 tile-major tree GEMV
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 3.908 ms; wall incl. recording/wait 4.322 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 235.402 tok/s; 19 submissions
Prefill: 236.586 tok/s; 46.495 ms
Decode: 207.909 tok/s; 303.018 ms; 63 forwards; 64 generated tokens
Configuration: v0.38 row-major tree GEMV 2 rows
GEMV geometry: 2 rows/group; 32 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 4.062 ms; wall incl. recording/wait 4.547 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 230.246 tok/s; 19 submissions
Prefill: 231.315 tok/s; 47.554 ms
Decode: 204.639 tok/s; 307.859 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 4 rows
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 3.474 ms; wall incl. recording/wait 3.996 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 261.853 tok/s; 19 submissions
Prefill: 264.762 tok/s; 41.547 ms
Decode: 231.143 tok/s; 272.559 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 2 rows
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 3.358 ms; wall incl. recording/wait 3.743 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 272.948 tok/s; 19 submissions
Prefill: 274.000 tok/s; 40.146 ms
Decode: 238.156 tok/s; 264.533 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 1 row
GEMV geometry: 1 rows/group; 64 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 3.242 ms; wall incl. recording/wait 3.706 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 278.881 tok/s; 19 submissions
Prefill: 280.777 tok/s; 39.177 ms
Decode: 243.416 tok/s; 258.816 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 15.247 tok/s
Peak observed app usage (sampled between tokens): 1432.383 MiB
After inference and release: debugger attached; usage 303.117 MiB; current limit 5120.000 MiB; expected limit 5120 MiB
```

## advanced39-debug-report.txt

```text
ConsoleGrid Advanced v0.39.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 28.891 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CGQ03101 | 1100.048 M parameters | 22 layers; hidden 2048; FFN 5632; vocab 32000; context 128
Packed weights + scales + norms: 655.977 MiB; KV cache 5.500 MiB
CPU compact group32 workers 1
Prefill: 5.970 tok/s; 1842.438 ms
Decode: 5.717 tok/s; 11020.145 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 2
Prefill: 7.369 tok/s; 1492.646 ms
Decode: 7.263 tok/s; 8673.539 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 4
Prefill: 12.022 tok/s; 914.979 ms
Decode: 11.793 tok/s; 5342.058 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers 8
Prefill: 13.929 tok/s; 789.718 ms
Decode: 13.648 tok/s; 4616.084 ms; 63 forwards; 64 generated tokens
Best CPU workers 8; 13.648 tok/s
Configuration: v0.35 parallel RMS + tree GEMV
GPU full-token resident (experimental): embeddings, RMS, W4A8, RoPE, KV, attention, SwiGLU, classifier, argmax; one submission per forward
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.557 MiB
GEMV geometry: 4 rows/group; 16 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 22.896 ms; wall incl. recording/wait 32.189 ms
Strict numeric validation: FAIL; experimental tolerance (relative L2 <= 0.05, all top-1): PASS
Teacher-forced full-token GPU (including waits), 19 forwards: 41.858 tok/s; 19 submissions
Prefill: 42.525 tok/s; 258.674 ms
Decode: 35.111 tok/s; 1794.325 ms; 63 forwards; 64 generated tokens
Full-token result experimental only; not eligible as fastest validated path.
Configuration: v0.38 tile-major tree GEMV
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.526 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 19.976 ms; wall incl. recording/wait 20.929 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 47.651 tok/s; 19 submissions
Prefill: 47.656 tok/s; 230.821 ms
Decode: 41.674 tok/s; 1511.719 ms; 63 forwards; 64 generated tokens
Configuration: v0.38 row-major tree GEMV 2 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.522 MiB
GEMV geometry: 2 rows/group; 32 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 334 dispatches; total 19.931 ms; wall incl. recording/wait 20.841 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 46.828 tok/s; 19 submissions
Prefill: 48.058 tok/s; 228.889 ms
Decode: 41.564 tok/s; 1515.743 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 4 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.518 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 17.131 ms; wall incl. recording/wait 18.368 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 54.405 tok/s; 19 submissions
Prefill: 55.864 tok/s; 196.908 ms
Decode: 47.499 tok/s; 1326.333 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 2 rows
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.487 MiB
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 16.529 ms; wall incl. recording/wait 17.796 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 56.527 tok/s; 19 submissions
Prefill: 56.424 tok/s; 194.952 ms
Decode: 48.471 tok/s; 1299.747 ms; 63 forwards; 64 generated tokens
Configuration: v0.39 swizzled tile 1 row
Full-token packed model 655.977 MiB; KV 5.500 MiB; measured GPU cap 939.483 MiB
GEMV geometry: 1 rows/group; 64 lanes/row (tiled variants)
GPU timestamp profile: position 0, dispatch intervals incl. barriers; 335 dispatches; total 16.075 ms; wall incl. recording/wait 16.966 ms
Teacher-forced full-token GPU (including waits), 19 forwards: 57.077 tok/s; 19 submissions
Prefill: 58.191 tok/s; 189.033 ms
Decode: 49.615 tok/s; 1269.776 ms; 63 forwards; 64 generated tokens
Fastest validated configuration: CPU only; 13.648 tok/s
Peak observed app usage (sampled between tokens): 1436.383 MiB
After inference and release: debugger attached; usage 298.965 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## benchmark-report-2.txt

```text
ConsoleGrid Benchmark v0.2.0 preview | Release x64 | FP32
App memory usage: 17.523 MiB
OS-reported app limit: 1024.000 MiB
Remaining reported budget: 1006.477 MiB
Bounded touched allocation: 64 MiB; observed app usage 82.191 MiB; page checksum 1753088 (not maximum)
CPU FP32 GEMM 512, 1 thread(s): 2.482 GFLOP/s; 108.168 ms; checksum -5.875; PASS
CPU FP32 GEMM 512, 2 thread(s): 4.837 GFLOP/s; 55.493 ms; checksum -5.875; PASS
CPU FP32 GEMM 512, 4 thread(s): 9.258 GFLOP/s; 28.995 ms; checksum -5.875; PASS
CPU FP32 GEMM 512, 8 thread(s): 16.489 GFLOP/s; 16.279 ms; checksum -5.875; PASS
CPU memcpy: 32 MiB per buffer; 29.167 effective read+write GB/s; PASS
D3D11 FL11.0 hardware probe: PASS (0x0)
D3D12 FL11.0 device: PASS
Shader model 6.0 probe: supported; benchmarks use cs_5_1
GPU FP32 GEMM 512: PASS; submit+wait 0.822 ms; 326.690 wall GFLOP/s; GPU timestamp 0.691 ms; 388.295 GFLOP/s
GPU FP32 GEMM 256: PASS; submit+wait 0.235 ms; 142.977 wall GFLOP/s; GPU timestamp 0.121 ms; 277.971 GFLOP/s
GPU FP32 GEMM 1024: PASS; submit+wait 5.220 ms; 411.405 wall GFLOP/s; GPU timestamp 5.074 ms; 423.258 GFLOP/s
GPU vector add (1M floats): PASS; submit+wait 0.206 ms; 60.976 effective wall GB/s; GPU timestamp 0.089 ms; 141.123 effective GB/s
```

## benchmark-report.txt

```text
ConsoleGrid Benchmark v0.1.0 | Release x64 | FP32
App memory usage: 27.355 MiB
OS-reported app limit: 1024.000 MiB
Remaining reported budget: 996.645 MiB
Bounded touched allocation: 64 MiB; observed app usage 91.531 MiB; page checksum 1753088 (not maximum)
CPU FP32 GEMM 512, 1 thread(s): 2.489 GFLOP/s; 107.835 ms; checksum -5.875; PASS
CPU FP32 GEMM 512, 2 thread(s): 4.809 GFLOP/s; 55.820 ms; checksum -5.875; PASS
CPU FP32 GEMM 512, 4 thread(s): 9.331 GFLOP/s; 28.767 ms; checksum -5.875; PASS
CPU memcpy: 32 MiB per buffer; 28.890 effective read+write GB/s; PASS
D3D11 FL11.0 hardware probe: PASS (0x0)
D3D12 FL11.0 device: PASS
Shader model 6.0 probe: supported; benchmarks use cs_5_1
GPU FP32 GEMM 512: PASS; submit+wait 0.829 ms; 323.908 wall GFLOP/s; GPU timestamp 0.689 ms; 389.402 GFLOP/s
GPU vector add (1M floats): PASS; submit+wait 0.210 ms; 59.917 effective wall GB/s; GPU timestamp 0.093 ms; 135.882 effective GB/s
```

## firmware43-debug-report.txt

```text
ConsoleGrid Advanced v0.43.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: YES
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
HasExpandedResources: OK (HRESULT 0x0); expanded=YES
GetExpandedResourceExclusiveCpuCount: OK (HRESULT 0x0); expected exclusive CPU sets=6
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.215; commit limit 5120.000; commit available 5092.223; virtual total 134217727.875; virtual available 134213255.207 MiB; load 0%
OS-visible counters may describe only the app environment, not all console RAM.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.266; commit limit 5120.000; commit available 5092.270; virtual total 134217727.875; virtual available 134213255.207 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.277; commit limit 5120.000; commit available 5092.250; virtual total 134217727.875; virtual available 134213254.891 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.258; commit limit 5120.000; commit available 5092.223; virtual total 134217727.875; virtual available 134213254.891 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5097.184; commit limit 5120.000; commit available 5093.316; virtual total 134217727.875; virtual available 134213254.891 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.906; commit limit 5120.000; commit available 5093.316; virtual total 134217727.875; virtual available 134213254.891 MiB; load 0%
```

## firmware43-normal-report.txt

```text
ConsoleGrid Advanced v0.43.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
HasExpandedResources: OK (HRESULT 0x0); expanded=YES
GetExpandedResourceExclusiveCpuCount: OK (HRESULT 0x0); expected exclusive CPU sets=6
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.297; commit limit 5120.000; commit available 5093.559; virtual total 134217727.875; virtual available 134213262.398 MiB; load 0%
OS-visible counters may describe only the app environment, not all console RAM.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.426; commit limit 5120.000; commit available 5093.699; virtual total 134217727.875; virtual available 134213262.398 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.191; commit limit 5120.000; commit available 5093.699; virtual total 134217727.875; virtual available 134213262.398 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.070; commit limit 5120.000; commit available 5090.996; virtual total 134217727.875; virtual available 134213262.078 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.086; commit limit 5120.000; commit available 5090.984; virtual total 134217727.875; virtual available 134213262.078 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5098.059; commit limit 5120.000; commit available 5090.949; virtual total 134217727.875; virtual available 134213262.078 MiB; load 0%
```

## game40-debug-report.txt

```text
ConsoleGrid Advanced v0.40.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: YES
App and DXGI budgets may overlap; never add them.
Initial memory: debugger attached; usage 28.922 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
After stage: debugger attached; usage 26.391 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Verified simultaneous CPU payload: 4032 MiB
Peak sampled app usage: 4066.477 MiB
Stop: headroom, pressure, or lifecycle
After stage: debugger attached; usage 26.453 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
CPU memcpy: 32 MiB per buffer; 29.076 effective read+write GB/s; PASS
512 x 512; threads 1; baseline 2.480 GFLOP/s (108.230 ms); AVX2/FMA 25.809 GFLOP/s (10.401 ms); speedup 10.406x; all output elements PASS; median 3
512 x 512; threads 4; baseline 3.041 GFLOP/s (88.264 ms); AVX2/FMA 4.221 GFLOP/s (63.599 ms); speedup 1.388x; all output elements PASS; median 3
512 x 512; threads 8; baseline 1.745 GFLOP/s (153.834 ms); AVX2/FMA 2.053 GFLOP/s (130.780 ms); speedup 1.176x; all output elements PASS; median 3
After stage: debugger attached; usage 26.730 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 35.150 ms; median submit+wait 0.162 ms; 1657.367 wall GFLOP/s; median GPU 0.116 ms; 2305.928 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 233.031 ms; median submit+wait 0.132 ms; 2030.740 wall GFLOP/s; median GPU 0.085 ms; 3163.568 GPU GFLOP/s; wall speedup vs baseline 1.225x; GPU speedup 1.372x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.658 ms; median submit+wait 0.373 ms; 2880.108 wall GFLOP/s; median GPU 0.320 ms; 3358.389 GPU GFLOP/s; wall speedup vs baseline 1.738x; GPU speedup 1.456x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 17.273 ms; median submit+wait 1.011 ms; 2123.904 wall GFLOP/s; median GPU 0.930 ms; 2310.205 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 14.379 ms; median submit+wait 0.620 ms; 3465.947 wall GFLOP/s; median GPU 0.570 ms; 3765.760 GPU GFLOP/s; wall speedup vs baseline 1.632x; GPU speedup 1.630x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 24.542 ms; median submit+wait 2.300 ms; 3734.532 wall GFLOP/s; median GPU 2.232 ms; 3848.157 GPU GFLOP/s; wall speedup vs baseline 1.758x; GPU speedup 1.666x
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 34.023 ms; median submit+wait 0.168 ms; 1599.353 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 231.505 ms; median submit+wait 0.135 ms; 1983.958 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.240x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.241 ms; median submit+wait 0.382 ms; 2810.519 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.757x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 17.118 ms; median submit+wait 0.994 ms; 2159.962 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 14.336 ms; median submit+wait 0.626 ms; 3428.459 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.587x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 24.334 ms; median submit+wait 2.333 ms; 3682.541 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.705x
After stage: debugger attached; usage 54.824 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Copy validation: PASS (all bytes, all rounds)
DEFAULT: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 6.421 ms
UPLOAD: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 7.457 ms
READBACK: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 5.027 ms
DEFAULT: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.827 ms
UPLOAD: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.002 ms
READBACK: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.588 ms
Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.
After stage: debugger attached; usage 58.070 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
LOCAL: budget 4147.200; usage 0.980 MiB
NON_LOCAL: budget 0.000; usage 0.000 MiB
LOCAL: budget 4147.200; usage 25.586 MiB
LOCAL: budget 4147.200; usage 33.590 MiB
LOCAL: budget 4147.200; usage 41.594 MiB
LOCAL: budget 4147.200; usage 49.598 MiB
LOCAL: budget 4147.200; usage 57.602 MiB
LOCAL: budget 4147.200; usage 65.605 MiB
LOCAL: budget 4147.200; usage 73.609 MiB
LOCAL: budget 4147.200; usage 81.613 MiB
LOCAL: budget 4147.200; usage 89.617 MiB
LOCAL: budget 4147.200; usage 97.621 MiB
LOCAL: budget 4147.200; usage 105.625 MiB
LOCAL: budget 4147.200; usage 113.629 MiB
LOCAL: budget 4147.200; usage 121.633 MiB
LOCAL: budget 4147.200; usage 129.637 MiB
LOCAL: budget 4147.200; usage 137.641 MiB
LOCAL: budget 4147.200; usage 145.645 MiB
LOCAL: budget 4147.200; usage 1.574 MiB
Allocated logical DEFAULT payload: 128 MiB; written 128 MiB; verified simultaneous GPU payload: 128 MiB.
After stage: debugger attached; usage 178.434 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## game40-normal-report.txt

```text
ConsoleGrid Advanced v0.40.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
App and DXGI budgets may overlap; never add them.
Initial memory: debugger not attached; usage 27.383 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
After stage: debugger not attached; usage 24.762 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Verified simultaneous CPU payload: 4032 MiB
Peak sampled app usage: 4064.895 MiB
Stop: headroom, pressure, or lifecycle
After stage: debugger not attached; usage 24.875 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
CPU memcpy: 32 MiB per buffer; 29.699 effective read+write GB/s; PASS
512 x 512; threads 1; baseline 2.496 GFLOP/s (107.564 ms); AVX2/FMA 25.455 GFLOP/s (10.545 ms); speedup 10.200x; all output elements PASS; median 3
512 x 512; threads 4; baseline 9.114 GFLOP/s (29.452 ms); AVX2/FMA 73.627 GFLOP/s (3.646 ms); speedup 8.078x; all output elements PASS; median 3
512 x 512; threads 8; baseline 9.211 GFLOP/s (29.142 ms); AVX2/FMA 71.368 GFLOP/s (3.761 ms); speedup 7.748x; all output elements PASS; median 3
After stage: debugger not attached; usage 26.258 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 43.268 ms; median submit+wait 0.164 ms; 1635.405 wall GFLOP/s; median GPU 0.116 ms; 2317.103 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 241.164 ms; median submit+wait 0.131 ms; 2051.584 wall GFLOP/s; median GPU 0.084 ms; 3181.611 GPU GFLOP/s; wall speedup vs baseline 1.254x; GPU speedup 1.373x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.701 ms; median submit+wait 0.372 ms; 2890.132 wall GFLOP/s; median GPU 0.322 ms; 3339.124 GPU GFLOP/s; wall speedup vs baseline 1.767x; GPU speedup 1.441x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 16.727 ms; median submit+wait 0.957 ms; 2244.617 wall GFLOP/s; median GPU 0.904 ms; 2374.745 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 14.005 ms; median submit+wait 0.614 ms; 3498.322 wall GFLOP/s; median GPU 0.566 ms; 3797.268 GPU GFLOP/s; wall speedup vs baseline 1.559x; GPU speedup 1.599x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 24.890 ms; median submit+wait 2.303 ms; 3730.518 wall GFLOP/s; median GPU 2.232 ms; 3848.641 GPU GFLOP/s; wall speedup vs baseline 1.662x; GPU speedup 1.621x
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 34.448 ms; median submit+wait 0.165 ms; 1627.168 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 233.809 ms; median submit+wait 0.129 ms; 2085.470 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.282x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.247 ms; median submit+wait 0.370 ms; 2899.670 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.782x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 16.020 ms; median submit+wait 0.955 ms; 2248.860 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 13.890 ms; median submit+wait 0.625 ms; 3437.646 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.529x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 24.215 ms; median submit+wait 2.334 ms; 3680.753 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.637x
After stage: debugger not attached; usage 53.098 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Copy validation: PASS (all bytes, all rounds)
DEFAULT: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 6.410 ms
UPLOAD: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 7.583 ms
READBACK: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 5.006 ms
DEFAULT: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.848 ms
UPLOAD: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.027 ms
READBACK: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.564 ms
Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.
After stage: debugger not attached; usage 56.293 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
LOCAL: budget 4147.200; usage 0.980 MiB
NON_LOCAL: budget 0.000; usage 0.000 MiB
LOCAL: budget 4147.200; usage 25.586 MiB
LOCAL: budget 4147.200; usage 33.590 MiB
LOCAL: budget 4147.200; usage 41.594 MiB
LOCAL: budget 4147.200; usage 49.598 MiB
LOCAL: budget 4147.200; usage 57.602 MiB
LOCAL: budget 4147.200; usage 65.605 MiB
LOCAL: budget 4147.200; usage 73.609 MiB
LOCAL: budget 4147.200; usage 81.613 MiB
LOCAL: budget 4147.200; usage 89.617 MiB
LOCAL: budget 4147.200; usage 97.621 MiB
LOCAL: budget 4147.200; usage 105.625 MiB
LOCAL: budget 4147.200; usage 113.629 MiB
LOCAL: budget 4147.200; usage 121.633 MiB
LOCAL: budget 4147.200; usage 129.637 MiB
LOCAL: budget 4147.200; usage 137.641 MiB
LOCAL: budget 4147.200; usage 145.645 MiB
LOCAL: budget 4147.200; usage 1.574 MiB
Allocated logical DEFAULT payload: 128 MiB; written 128 MiB; verified simultaneous GPU payload: 128 MiB.
After stage: debugger not attached; usage 176.648 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## game50-normal-report.txt

```text
ConsoleGrid 7B Edition v0.51.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
App and DXGI budgets may overlap; never add them.
Initial memory: debugger not attached; usage 24.758 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
After stage: debugger not attached; usage 25.605 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Verified simultaneous CPU payload: 4032 MiB
Peak sampled app usage: 4065.730 MiB
Stop: headroom, pressure, or lifecycle
After stage: debugger not attached; usage 25.727 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
CPU memcpy: 32 MiB per buffer; 29.405 effective read+write GB/s; PASS
512 x 512; threads 1; baseline 2.478 GFLOP/s (108.334 ms); AVX2/FMA 25.542 GFLOP/s (10.510 ms); speedup 10.308x; all output elements PASS; median 3
512 x 512; threads 4; baseline 9.125 GFLOP/s (29.419 ms); AVX2/FMA 74.821 GFLOP/s (3.588 ms); speedup 8.200x; all output elements PASS; median 3
512 x 512; threads 8; baseline 9.224 GFLOP/s (29.103 ms); AVX2/FMA 70.356 GFLOP/s (3.815 ms); speedup 7.628x; all output elements PASS; median 3
After stage: debugger not attached; usage 25.977 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 43.880 ms; median submit+wait 0.164 ms; 1638.100 wall GFLOP/s; median GPU 0.116 ms; 2318.708 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 246.475 ms; median submit+wait 0.131 ms; 2042.033 wall GFLOP/s; median GPU 0.085 ms; 3156.110 GPU GFLOP/s; wall speedup vs baseline 1.247x; GPU speedup 1.361x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.635 ms; median submit+wait 0.376 ms; 2859.042 wall GFLOP/s; median GPU 0.323 ms; 3320.902 GPU GFLOP/s; wall speedup vs baseline 1.745x; GPU speedup 1.432x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 16.690 ms; median submit+wait 0.953 ms; 2252.951 wall GFLOP/s; median GPU 0.909 ms; 2361.550 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 14.536 ms; median submit+wait 0.649 ms; 3310.279 wall GFLOP/s; median GPU 0.569 ms; 3773.189 GPU GFLOP/s; wall speedup vs baseline 1.469x; GPU speedup 1.598x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 24.296 ms; median submit+wait 2.305 ms; 3727.127 wall GFLOP/s; median GPU 2.248 ms; 3820.839 GPU GFLOP/s; wall speedup vs baseline 1.654x; GPU speedup 1.618x
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 34.152 ms; median submit+wait 0.166 ms; 1613.330 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 234.789 ms; median submit+wait 0.136 ms; 1968.218 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.220x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 6.544 ms; median submit+wait 0.375 ms; 2864.702 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.776x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 16.044 ms; median submit+wait 0.990 ms; 2169.105 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23)
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 13.818 ms; median submit+wait 0.627 ms; 3424.566 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.579x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 23.868 ms; median submit+wait 2.311 ms; 3716.767 wall GFLOP/s; GPU timestamp unavailable/disabled (COMPUTE unreliable in v0.23); wall speedup vs baseline 1.714x
After stage: debugger not attached; usage 54.043 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Copy validation: PASS (all bytes, all rounds)
DEFAULT: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 5.887 ms
UPLOAD: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 7.497 ms
READBACK: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 4.805 ms
DEFAULT: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.832 ms
UPLOAD: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.973 ms
READBACK: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.571 ms
Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.
After stage: debugger not attached; usage 57.336 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
LOCAL: budget 4147.200; usage 0.980; reservation 0.000; available 2188.800 MiB
NON_LOCAL: budget 0.000; usage 0.000; reservation 0.000; available 0.000 MiB
LOCAL: budget 4147.200; usage 25.586; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 33.590; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 41.594; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 49.598; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 57.602; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 65.605; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 73.609; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 81.613; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 89.617; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 97.621; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 105.625; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 113.629; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 121.633; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 129.637; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 137.641; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 145.645; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 1.574; reservation 0.000; available 2188.800 MiB
Allocated logical DEFAULT payload: 128 MiB; written 128 MiB; verified simultaneous GPU payload: 128 MiB.
After stage: debugger not attached; usage 177.738 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## high-performance-debug-report.txt

```text
ConsoleGrid High Performance v0.23.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: YES
Before performance benchmark: debugger attached; usage 24.461 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
512 x 512; threads 1; baseline 2.487 GFLOP/s (107.919 ms); AVX2/FMA 25.540 GFLOP/s (10.510 ms); speedup 10.268x; all output elements PASS; median 3
512 x 512; threads 4; baseline 3.044 GFLOP/s (88.177 ms); AVX2/FMA 4.671 GFLOP/s (57.474 ms); speedup 1.534x; all output elements PASS; median 3
512 x 512; threads 8; baseline 2.184 GFLOP/s (122.921 ms); AVX2/FMA 2.338 GFLOP/s (114.827 ms); speedup 1.070x; all output elements PASS; median 3
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 58.523 ms; median submit+wait 0.827 ms; 324.595 wall GFLOP/s; median GPU 0.685 ms; 391.738 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 255.653 ms; median submit+wait 0.595 ms; 451.276 wall GFLOP/s; median GPU 0.475 ms; 564.630 GPU GFLOP/s; wall speedup vs baseline 1.390x; GPU speedup 1.441x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 17.779 ms; median submit+wait 2.011 ms; 533.866 wall GFLOP/s; median GPU 1.858 ms; 577.851 GPU GFLOP/s; wall speedup vs baseline 1.645x; GPU speedup 1.475x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 45.916 ms; median submit+wait 5.240 ms; 409.828 wall GFLOP/s; median GPU 5.093 ms; 421.650 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 33.986 ms; median submit+wait 3.217 ms; 667.575 wall GFLOP/s; median GPU 3.060 ms; 701.774 GPU GFLOP/s; wall speedup vs baseline 1.629x; GPU speedup 1.664x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 88.129 ms; median submit+wait 12.318 ms; 697.335 wall GFLOP/s; median GPU 12.155 ms; 706.671 GPU GFLOP/s; wall speedup vs baseline 1.702x; GPU speedup 1.676x
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 10.847 ms; median submit+wait 0.892 ms; 301.070 wall GFLOP/s; median GPU 0.696 ms; 385.644 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 9.235 ms; median submit+wait 0.651 ms; 412.624 wall GFLOP/s; median GPU 0.008 ms; 34023.427 GPU GFLOP/s; wall speedup vs baseline 1.371x; GPU speedup 88.225x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 17.773 ms; median submit+wait 2.061 ms; 521.000 wall GFLOP/s; median GPU 1.393 ms; 770.800 GPU GFLOP/s; wall speedup vs baseline 1.730x; GPU speedup 1.999x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 46.333 ms; median submit+wait 5.296 ms; 405.503 wall GFLOP/s; median GPU 5.085 ms; 422.309 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 33.942 ms; median submit+wait 3.272 ms; 656.288 wall GFLOP/s; median GPU 3.064 ms; 700.777 GPU GFLOP/s; wall speedup vs baseline 1.618x; GPU speedup 1.659x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 88.947 ms; median submit+wait 12.337 ms; 696.253 wall GFLOP/s; median GPU 12.137 ms; 707.755 GPU GFLOP/s; wall speedup vs baseline 1.717x; GPU speedup 1.676x
After performance benchmark: debugger attached; usage 53.047 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## high-performance-normal-report(1).txt

```text
ConsoleGrid High Performance v0.23.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: NO
Before performance benchmark: debugger not attached; usage 23.211 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
512 x 512; threads 1; baseline 2.473 GFLOP/s (108.561 ms); AVX2/FMA 25.219 GFLOP/s (10.644 ms); speedup 10.199x; all output elements PASS; median 3
512 x 512; threads 4; baseline 9.311 GFLOP/s (28.830 ms); AVX2/FMA 76.513 GFLOP/s (3.508 ms); speedup 8.218x; all output elements PASS; median 3
512 x 512; threads 8; baseline 16.516 GFLOP/s (16.253 ms); AVX2/FMA 99.823 GFLOP/s (2.689 ms); speedup 6.044x; all output elements PASS; median 3
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 40.887 ms; median submit+wait 0.837 ms; 320.562 wall GFLOP/s; median GPU 0.691 ms; 388.391 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 245.073 ms; median submit+wait 0.597 ms; 449.986 wall GFLOP/s; median GPU 0.471 ms; 569.905 GPU GFLOP/s; wall speedup vs baseline 1.404x; GPU speedup 1.467x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 17.885 ms; median submit+wait 2.004 ms; 535.729 wall GFLOP/s; median GPU 1.845 ms; 581.843 GPU GFLOP/s; wall speedup vs baseline 1.671x; GPU speedup 1.498x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 46.196 ms; median submit+wait 5.251 ms; 408.997 wall GFLOP/s; median GPU 5.078 ms; 422.888 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 33.893 ms; median submit+wait 3.194 ms; 672.407 wall GFLOP/s; median GPU 3.046 ms; 705.037 GPU GFLOP/s; wall speedup vs baseline 1.644x; GPU speedup 1.667x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 87.766 ms; median submit+wait 12.236 ms; 702.046 wall GFLOP/s; median GPU 12.058 ms; 712.370 GPU GFLOP/s; wall speedup vs baseline 1.717x; GPU speedup 1.685x
N=512; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 10.883 ms; median submit+wait 0.885 ms; 303.379 wall GFLOP/s; median GPU 0.693 ms; 387.542 GPU GFLOP/s
N=512; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 9.354 ms; median submit+wait 0.664 ms; 404.028 wall GFLOP/s; median GPU 0.008 ms; 33937.182 GPU GFLOP/s; wall speedup vs baseline 1.332x; GPU speedup 87.570x
N=512; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 17.888 ms; median submit+wait 2.053 ms; 522.892 wall GFLOP/s; median GPU 1.385 ms; 775.140 GPU GFLOP/s; wall speedup vs baseline 1.724x; GPU speedup 2.000x
N=1024; baseline16; dispatches/submission 1; final full-matrix result PASS; test total 46.067 ms; median submit+wait 5.296 ms; 405.500 wall GFLOP/s; median GPU 5.084 ms; 422.396 GPU GFLOP/s
N=1024; blocked32; dispatches/submission 1; final full-matrix result PASS; test total 33.906 ms; median submit+wait 3.278 ms; 655.181 wall GFLOP/s; median GPU 3.063 ms; 701.050 GPU GFLOP/s; wall speedup vs baseline 1.616x; GPU speedup 1.660x
N=1024; blocked32; dispatches/submission 4; final full-matrix result PASS; test total 88.541 ms; median submit+wait 12.358 ms; 695.071 wall GFLOP/s; median GPU 12.145 ms; 707.264 GPU GFLOP/s; wall speedup vs baseline 1.714x; GPU speedup 1.674x
After performance benchmark: debugger not attached; usage 51.352 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## memory-observation-report.txt

```text
ConsoleGrid Memory Validation v0.21.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: NO
```

## memory-request-report-2.txt

```text
ConsoleGrid Memory Validation v0.21.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: YES
Request to OS via documented TrySetAppMemoryUsageLimit: 4096 MiB
API returned: false
Final change in reported limit (MiB): 0.000
```

## memory-request-report.txt

```text
ConsoleGrid Memory Validation v0.21.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: NO
```

## memory-validation-report.txt

```text
ConsoleGrid Memory Validation v0.21.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: YES
Before validation: debugger attached; usage 24.324 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
Page validation PASS
Verified simultaneous CPU payload: 1536 MiB out of 1536 MiB allocated; target 1536 MiB, reserve 512 MiB.
After release: debugger attached; usage 29.531 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
Page sampling only; not a full byte test or physical RAM inventory.
```

## memory41-debug-report.txt

```text
ConsoleGrid Advanced v0.41.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: YES
Request 6 GiB (6144 MiB); before 5120.000 MiB
API returned: false
Request 8 GiB (8192 MiB); before 5120.000 MiB
Request 10 GiB (10240 MiB); before 5120.000 MiB
Request 12 GiB (12288 MiB); before 5120.000 MiB
Requests attempted: 4; API true: 0
Peak sampled limit: 5120.000 MiB
Final reported limit: 5120.000 MiB
Observed limit above 5 GiB: NO
Final change vs baseline: 0.000 MiB
```

## memory41-normal-report.txt

```text
ConsoleGrid Advanced v0.41.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Request 6 GiB (6144 MiB); before 5120.000 MiB
API returned: false
Request 8 GiB (8192 MiB); before 5120.000 MiB
Request 10 GiB (10240 MiB); before 5120.000 MiB
Request 12 GiB (12288 MiB); before 5120.000 MiB
Requests attempted: 4; API true: 0
Peak sampled limit: 5120.000 MiB
Final reported limit: 5120.000 MiB
Observed limit above 5 GiB: NO
Final change vs baseline: 0.000 MiB
```

## mixed-mac-report(1).txt

```text
MIX_DEVICE Mac Metal MPS: Apple M3
MIX_N 1024
MIX_OPS 2147483648
MIX_WARMUP PASS max_error 0
```

## mixed-mac-report(2).txt

```text
MIX_DEVICE Mac Metal MPS: Apple M3
MIX_N 1024
MIX_OPS 2147483648
MIX_WARMUP PASS max_error 0
MIX_VALID PASS max_error 0
MIX_TOTAL 88384
Local sustained TFLOP/s: 2.10015
MIX_COMPLETE PASS
```

## mixed-mac-report.txt

```text
MIX_DEVICE Mac Metal MPS: Apple M3
MIX_N 1024
MIX_OPS 2147483648
MIX_WARMUP PASS max_error 0
MIX_VALID PASS max_error 0
MIX_TOTAL 87788
Local sustained TFLOP/s: 2.08421
MIX_COMPLETE PASS
```

## mixed-xbox-report.txt

```text
ConsoleGrid Mixed v0.50.1 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Before Mixed benchmark: debugger not attached; usage 36.898 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
MIX_DEVICE Xbox D3D12 DIRECT: SraKmd_arden
MIX_N 1024
MIX_OPS 2147483648
MIX_WARMUP PASS max_error 0.000
MIX_VALID PASS max_error 0.000
MIX_TOTAL 51320
Local sustained TFLOP/s (2*N^3 per GEMM): 3.667
MIX_COMPLETE PASS
After Mixed benchmark: debugger not attached; usage 54.270 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## os42-debug-report.txt

```text
ConsoleGrid Advanced v0.42.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: YES
HasExpandedResources: OK (HRESULT 0x0); expanded=YES
GetExpandedResourceExclusiveCpuCount: OK (HRESULT 0x0); expected exclusive CPU sets=6
GlobalMemoryStatusEx: physical total 5120.000; physical available 5093.109; commit limit 5120.000; commit available 5091.992; virtual total 134217727.875; virtual available 134213257.453 MiB; load 0%
OS-visible counters may describe only the app environment, not all console RAM.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5093.156; commit limit 5120.000; commit available 5092.047; virtual total 134217727.875; virtual available 134213257.453 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5092.879; commit limit 5120.000; commit available 5091.984; virtual total 134217727.875; virtual available 134213257.137 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5092.863; commit limit 5120.000; commit available 5091.980; virtual total 134217727.875; virtual available 134213257.137 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5093.730; commit limit 5120.000; commit available 5093.102; virtual total 134217727.875; virtual available 134213257.137 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5093.633; commit limit 5120.000; commit available 5093.117; virtual total 134217727.875; virtual available 134213257.152 MiB; load 0%
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Virtual reserve returned success (6144 MiB addresses, 0 MiB payload committed).
Committed 32 MiB; simultaneously page-verified 32 MiB.
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
LOCAL: budget 4147.200; usage 0.980; reservation 0.000; available 2188.800 MiB
NON_LOCAL: budget 0.000; usage 0.000; reservation 0.000; available 0.000 MiB
LOCAL: budget 4147.200; usage 25.586; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 33.590; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 41.594; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 49.598; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 57.602; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 65.605; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 73.609; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 81.613; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 89.617; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 97.621; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 105.625; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 113.629; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 121.633; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 129.637; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 137.641; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 145.645; reservation 0.000; available 2188.800 MiB
SetVideoMemoryReservation HRESULT 0x0
LOCAL: budget 4147.200; usage 145.645; reservation 64.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 1.574; reservation 0.000; available 2188.800 MiB
Allocated logical DEFAULT payload: 128 MiB; written 128 MiB; verified simultaneous GPU payload: 128 MiB.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5075.730; commit limit 5120.000; commit available 4949.090; virtual total 134217727.875; virtual available 134213171.598 MiB; load 0%
```

## os42-normal-report.txt

```text
ConsoleGrid Advanced v0.42.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
HasExpandedResources: OK (HRESULT 0x0); expanded=YES
GetExpandedResourceExclusiveCpuCount: OK (HRESULT 0x0); expected exclusive CPU sets=6
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.086; commit limit 5120.000; commit available 5092.074; virtual total 134217727.875; virtual available 134213264.656 MiB; load 0%
OS-visible counters may describe only the app environment, not all console RAM.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.156; commit limit 5120.000; commit available 5092.156; virtual total 134217727.875; virtual available 134213264.656 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.160; commit limit 5120.000; commit available 5092.160; virtual total 134217727.875; virtual available 134213264.656 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.129; commit limit 5120.000; commit available 5091.961; virtual total 134217727.875; virtual available 134213264.340 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5096.195; commit limit 5120.000; commit available 5091.965; virtual total 134217727.875; virtual available 134213264.340 MiB; load 0%
GlobalMemoryStatusEx: physical total 5120.000; physical available 5095.949; commit limit 5120.000; commit available 5091.984; virtual total 134217727.875; virtual available 134213264.340 MiB; load 0%
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Virtual reserve returned success (6144 MiB addresses, 0 MiB payload committed).
Committed 32 MiB; simultaneously page-verified 32 MiB.
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
LOCAL: budget 4147.200; usage 0.980; reservation 0.000; available 2188.800 MiB
NON_LOCAL: budget 0.000; usage 0.000; reservation 0.000; available 0.000 MiB
LOCAL: budget 4147.200; usage 25.586; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 33.590; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 41.594; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 49.598; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 57.602; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 65.605; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 73.609; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 81.613; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 89.617; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 97.621; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 105.625; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 113.629; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 121.633; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 129.637; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 137.641; reservation 0.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 145.645; reservation 0.000; available 2188.800 MiB
SetVideoMemoryReservation HRESULT 0x0
LOCAL: budget 4147.200; usage 145.645; reservation 64.000; available 2188.800 MiB
LOCAL: budget 4147.200; usage 1.574; reservation 0.000; available 2188.800 MiB
Allocated logical DEFAULT payload: 128 MiB; written 128 MiB; verified simultaneous GPU payload: 128 MiB.
GlobalMemoryStatusEx: physical total 5120.000; physical available 5075.109; commit limit 5120.000; commit available 4950.473; virtual total 134217727.875; virtual available 134213179.789 MiB; load 0%
```

## quantized-debug-report.txt

```text
ConsoleGrid Quantized v0.24.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before quantized benchmark: debugger attached; usage 26.891 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CPU decode-like GEMV: FP32 vs W8A8 vs W4A8; symmetric per-row scale, integer accumulation. Synthetic data only.
N=1024; FP32 weights 4.000 MiB; Q8 incl scales 1.004 MiB; Q4 incl scales 0.504 MiB
W8A8 approximation relative L2 error 0.566%; max absolute error 0.190
W4A8 approximation relative L2 error 7.282%; max absolute error 2.786
Threads 1; FP32 0.246 ms (8.533 GFLOP/s); W8A8 0.092 ms (22.822 GOP/s, 2.675x); W4A8 0.065 ms (32.105 GOP/s, 3.762x); integer exact PASS, FP32 tolerance PASS
Threads 4; FP32 57.167 ms (0.037 GFLOP/s); W8A8 54.525 ms (0.038 GOP/s, 1.048x); W4A8 54.762 ms (0.038 GOP/s, 1.044x); integer exact PASS, FP32 tolerance PASS
Threads 8; FP32 116.629 ms (0.018 GFLOP/s); W8A8 113.564 ms (0.018 GOP/s, 1.027x); W4A8 115.760 ms (0.018 GOP/s, 1.008x); integer exact PASS, FP32 tolerance PASS
N=4096; FP32 weights 64.000 MiB; Q8 incl scales 16.016 MiB; Q4 incl scales 8.016 MiB
W8A8 approximation relative L2 error 0.566%; max absolute error 0.428
W4A8 approximation relative L2 error 7.347%; max absolute error 6.254
Threads 1; FP32 6.297 ms (5.328 GFLOP/s); W8A8 2.124 ms (15.794 GOP/s, 2.964x); W4A8 1.478 ms (22.707 GOP/s, 4.261x); integer exact PASS, FP32 tolerance PASS
Threads 4; FP32 60.826 ms (0.552 GFLOP/s); W8A8 59.736 ms (0.562 GOP/s, 1.018x); W4A8 57.738 ms (0.581 GOP/s, 1.053x); integer exact PASS, FP32 tolerance PASS
Threads 8; FP32 113.821 ms (0.295 GFLOP/s); W8A8 111.711 ms (0.300 GOP/s, 1.019x); W4A8 115.458 ms (0.291 GOP/s, 0.986x); integer exact PASS, FP32 tolerance PASS
Median of 3 after warm-up. Includes output allocation and thread creation; excludes quantization/dequantization. GOP/s counts integer multiply+add, not FP32 FLOPS or tokens/s.
GPU packed W8A8/W4A8, exact integer GEMV; DIRECT queue; no GPU timestamps.
N=1024; W8A8; SM5.1; DEFAULT copied weights; 0.137 ms; 15.256 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM5.1; direct UPLOAD SRV; 0.147 ms; 14.259 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM6.4; DEFAULT copied weights; 0.137 ms; 15.346 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM6.4; direct UPLOAD SRV; 0.133 ms; 15.816 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM5.1; DEFAULT copied weights; 0.135 ms; 15.489 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM5.1; direct UPLOAD SRV; 0.139 ms; 15.129 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM6.4; DEFAULT copied weights; 0.126 ms; 16.628 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM6.4; direct UPLOAD SRV; 0.138 ms; 15.195 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM5.1; DEFAULT copied weights; 0.409 ms; 82.043 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM5.1; direct UPLOAD SRV; 0.425 ms; 78.967 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM6.4; DEFAULT copied weights; 0.373 ms; 90.073 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM6.4; direct UPLOAD SRV; 0.416 ms; 80.595 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM5.1; DEFAULT copied weights; 0.387 ms; 86.754 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM5.1; direct UPLOAD SRV; 0.398 ms; 84.297 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM6.4; DEFAULT copied weights; 0.259 ms; 129.504 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM6.4; direct UPLOAD SRV; 0.265 ms; 126.772 wall GOP/s; all integer outputs PASS
After quantized benchmark: debugger attached; usage 64.133 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## quantized-normal-report.txt

```text
ConsoleGrid Quantized v0.24.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before quantized benchmark: debugger not attached; usage 25.586 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
CPU decode-like GEMV: FP32 vs W8A8 vs W4A8; symmetric per-row scale, integer accumulation. Synthetic data only.
N=1024; FP32 weights 4.000 MiB; Q8 incl scales 1.004 MiB; Q4 incl scales 0.504 MiB
W8A8 approximation relative L2 error 0.566%; max absolute error 0.190
W4A8 approximation relative L2 error 7.282%; max absolute error 2.786
Threads 1; FP32 0.351 ms (5.980 GFLOP/s); W8A8 0.123 ms (17.060 GOP/s, 2.853x); W4A8 0.104 ms (20.074 GOP/s, 3.357x); integer exact PASS, FP32 tolerance PASS
Threads 4; FP32 0.524 ms (4.006 GFLOP/s); W8A8 0.517 ms (4.055 GOP/s, 1.012x); W4A8 0.406 ms (5.165 GOP/s, 1.289x); integer exact PASS, FP32 tolerance PASS
Threads 8; FP32 0.665 ms (3.153 GFLOP/s); W8A8 0.649 ms (3.230 GOP/s, 1.025x); W4A8 0.632 ms (3.320 GOP/s, 1.053x); integer exact PASS, FP32 tolerance PASS
N=4096; FP32 weights 64.000 MiB; Q8 incl scales 16.016 MiB; Q4 incl scales 8.016 MiB
W8A8 approximation relative L2 error 0.566%; max absolute error 0.428
W4A8 approximation relative L2 error 7.347%; max absolute error 6.254
Threads 1; FP32 6.546 ms (5.126 GFLOP/s); W8A8 2.113 ms (15.878 GOP/s, 3.098x); W4A8 1.514 ms (22.168 GOP/s, 4.325x); integer exact PASS, FP32 tolerance PASS
Threads 4; FP32 2.624 ms (12.790 GFLOP/s); W8A8 1.060 ms (31.640 GOP/s, 2.474x); W4A8 0.839 ms (40.000 GOP/s, 3.128x); integer exact PASS, FP32 tolerance PASS
Threads 8; FP32 2.465 ms (13.614 GFLOP/s); W8A8 0.953 ms (35.209 GOP/s, 2.586x); W4A8 0.792 ms (42.354 GOP/s, 3.111x); integer exact PASS, FP32 tolerance PASS
Median of 3 after warm-up. Includes output allocation and thread creation; excludes quantization/dequantization. GOP/s counts integer multiply+add, not FP32 FLOPS or tokens/s.
GPU packed W8A8/W4A8, exact integer GEMV; DIRECT queue; no GPU timestamps.
N=1024; W8A8; SM5.1; DEFAULT copied weights; 0.136 ms; 15.433 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM5.1; direct UPLOAD SRV; 0.142 ms; 14.774 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM6.4; DEFAULT copied weights; 0.138 ms; 15.145 wall GOP/s; all integer outputs PASS
N=1024; W8A8; SM6.4; direct UPLOAD SRV; 0.147 ms; 14.269 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM5.1; DEFAULT copied weights; 0.136 ms; 15.383 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM5.1; direct UPLOAD SRV; 0.140 ms; 15.015 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM6.4; DEFAULT copied weights; 0.122 ms; 17.132 wall GOP/s; all integer outputs PASS
N=1024; W4A8; SM6.4; direct UPLOAD SRV; 0.137 ms; 15.362 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM5.1; DEFAULT copied weights; 0.402 ms; 83.533 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM5.1; direct UPLOAD SRV; 0.442 ms; 75.964 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM6.4; DEFAULT copied weights; 0.385 ms; 87.168 wall GOP/s; all integer outputs PASS
N=4096; W8A8; SM6.4; direct UPLOAD SRV; 0.450 ms; 74.575 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM5.1; DEFAULT copied weights; 0.379 ms; 88.598 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM5.1; direct UPLOAD SRV; 0.388 ms; 86.579 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM6.4; DEFAULT copied weights; 0.255 ms; 131.410 wall GOP/s; all integer outputs PASS
N=4096; W4A8; SM6.4; direct UPLOAD SRV; 0.265 ms; 126.753 wall GOP/s; all integer outputs PASS
After quantized benchmark: debugger not attached; usage 62.637 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## resident-int4-debug-report.txt

```text
ConsoleGrid Resident v0.25.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before resident benchmark: debugger attached; usage 26.887 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
CPU W4A8: identical integer GEMV, fresh threads vs persistent workers; preallocated result in pool.
N=1024; workers 1; startup + first job 5.054 ms; fresh 0.056 ms; persistent 0.065 ms; speedup 0.860x; persistent 32.115 GOP/s; PASS
N=1024; workers 4; startup + first job 25.160 ms; fresh 58.342 ms; persistent 0.046 ms; speedup 1267.585x; persistent 45.565 GOP/s; PASS
N=1024; workers 8; startup + first job 44.003 ms; fresh 107.041 ms; persistent 0.055 ms; speedup 1940.269x; persistent 38.014 GOP/s; PASS
N=4096; workers 1; startup + first job 9.028 ms; fresh 1.497 ms; persistent 1.493 ms; speedup 1.003x; persistent 22.480 GOP/s; PASS
N=4096; workers 4; startup + first job 20.713 ms; fresh 54.668 ms; persistent 0.432 ms; speedup 126.521x; persistent 77.656 GOP/s; PASS
N=4096; workers 8; startup + first job 38.063 ms; fresh 115.026 ms; persistent 0.326 ms; speedup 352.846x; persistent 102.929 GOP/s; PASS
Fresh 1 thread executes inline; persistent 1 uses a worker. Medians 5 after warm-up; excludes pool startup, quantization and dequantization. Different result allocation policy also contributes to measured difference.
GPU resident packed W4A8 dense network: integer accumulation, fixed-point scaling/rounding/clipping on GPU; DIRECT, wall time only.
N=1024; final reference nonzero 1018/1024; saturated 105/1024
N=1024; 8 distinct resident layers; packed weights 4.000 MiB; setup/upload/pipeline 35.893 ms; all intermediate vectors exact PASS
layers 1; separate 0.153 ms; batched 0.151 ms; speedup 1.019x; batched 13.927 GOP/s; 6641.076 synthetic chains/s; all output elements PASS
layers 4; separate 0.601 ms; batched 0.274 ms; speedup 2.198x; batched 30.654 GOP/s; 3654.250 synthetic chains/s; all output elements PASS
layers 8; separate 1.226 ms; batched 0.441 ms; speedup 2.781x; batched 38.062 GOP/s; 2268.654 synthetic chains/s; all output elements PASS
N=4096; final reference nonzero 4071/4096; saturated 386/4096
N=4096; 8 distinct resident layers; packed weights 64.000 MiB; setup/upload/pipeline 24.881 ms; all intermediate vectors exact PASS
layers 1; separate 0.424 ms; batched 0.424 ms; speedup 1.000x; batched 79.085 GOP/s; 2356.917 synthetic chains/s; all output elements PASS
layers 4; separate 1.705 ms; batched 1.387 ms; speedup 1.229x; batched 96.768 GOP/s; 720.979 synthetic chains/s; all output elements PASS
layers 8; separate 3.448 ms; batched 2.654 ms; speedup 1.299x; batched 101.134 GOP/s; 376.755 synthetic chains/s; all output elements PASS
After resident benchmark: debugger attached; usage 170.750 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## resident-int4-normal-report.txt

```text
ConsoleGrid Resident v0.25.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before resident benchmark: debugger not attached; usage 25.719 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
CPU W4A8: identical integer GEMV, fresh threads vs persistent workers; preallocated result in pool.
N=1024; workers 1; startup + first job 0.544 ms; fresh 0.060 ms; persistent 0.064 ms; speedup 0.936x; persistent 32.815 GOP/s; PASS
N=1024; workers 4; startup + first job 0.358 ms; fresh 0.563 ms; persistent 0.046 ms; speedup 12.217x; persistent 45.534 GOP/s; PASS
N=1024; workers 8; startup + first job 0.433 ms; fresh 0.745 ms; persistent 0.054 ms; speedup 13.756x; persistent 38.703 GOP/s; PASS
N=4096; workers 1; startup + first job 1.973 ms; fresh 1.491 ms; persistent 1.475 ms; speedup 1.011x; persistent 22.750 GOP/s; PASS
N=4096; workers 4; startup + first job 0.741 ms; fresh 0.958 ms; persistent 0.437 ms; speedup 2.194x; persistent 76.870 GOP/s; PASS
N=4096; workers 8; startup + first job 0.683 ms; fresh 0.911 ms; persistent 0.317 ms; speedup 2.868x; persistent 105.695 GOP/s; PASS
Fresh 1 thread executes inline; persistent 1 uses a worker. Medians 5 after warm-up; excludes pool startup, quantization and dequantization. Different result allocation policy also contributes to measured difference.
GPU resident packed W4A8 dense network: integer accumulation, fixed-point scaling/rounding/clipping on GPU; DIRECT, wall time only.
N=1024; final reference nonzero 1018/1024; saturated 105/1024
N=1024; 8 distinct resident layers; packed weights 4.000 MiB; setup/upload/pipeline 34.819 ms; all intermediate vectors exact PASS
layers 1; separate 0.151 ms; batched 0.152 ms; speedup 0.993x; batched 13.811 GOP/s; 6585.403 synthetic chains/s; all output elements PASS
layers 4; separate 0.601 ms; batched 0.276 ms; speedup 2.178x; batched 30.410 GOP/s; 3625.172 synthetic chains/s; all output elements PASS
layers 8; separate 1.217 ms; batched 0.443 ms; speedup 2.747x; batched 37.880 GOP/s; 2257.810 synthetic chains/s; all output elements PASS
N=4096; final reference nonzero 4071/4096; saturated 386/4096
N=4096; 8 distinct resident layers; packed weights 64.000 MiB; setup/upload/pipeline 24.682 ms; all intermediate vectors exact PASS
layers 1; separate 0.486 ms; batched 0.445 ms; speedup 1.091x; batched 75.376 GOP/s; 2246.378 synthetic chains/s; all output elements PASS
layers 4; separate 1.781 ms; batched 1.402 ms; speedup 1.270x; batched 95.713 GOP/s; 713.121 synthetic chains/s; all output elements PASS
layers 8; separate 3.416 ms; batched 2.659 ms; speedup 1.285x; batched 100.972 GOP/s; 376.151 synthetic chains/s; all output elements PASS
After resident benchmark: debugger not attached; usage 166.398 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## resource-monitor-report(1).txt

```text
ConsoleGrid Resource Monitor v0.20.0 | x64 | FP32
Build: Profile (optimized); benchmark without debugger
Copy validation: PASS (all bytes, all rounds)
DEFAULT: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 13.805 ms
UPLOAD: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 9.962 ms
READBACK: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 8.582 ms
DEFAULT: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.704 ms
UPLOAD: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.290 ms
READBACK: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.873 ms
Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.
```

## resource-monitor-report.txt

```text
ConsoleGrid Resource Monitor v0.20.0 | x64 | FP32
Build: Profile (optimized); benchmark without debugger
Copy validation: PASS (all bytes, all rounds)
DEFAULT: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 13.594 ms
UPLOAD: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 10.047 ms
READBACK: 40/40 successful; requested/successful 40.000/40.000 MiB cumulative; allocation CPU 8.040 ms
DEFAULT: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.650 ms
UPLOAD: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 1.198 ms
READBACK: 5/5 successful; requested/successful 5.000/5.000 MiB cumulative; allocation CPU 0.903 ms
Timing: CPU wall clock; includes validation, allocation and synchronization. Not model inference throughput.
```

## ssd48-debug-report.txt

```text
ConsoleGrid Advanced v0.48.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: YES
Before SSD streaming: debugger attached; usage 27.715 MiB; current limit 3168.000 MiB; expected limit 1024 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Peak observed app usage before interruption: 27.715 MiB
Error: Missing pair: copy model.cgq and tokenizer.bin to this app LocalState
```

## ssd48-normal-report.txt

```text
ConsoleGrid Advanced v0.48.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Before SSD streaming: debugger not attached; usage 26.422 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Model 65.347 MiB; layers 12; hidden 768; vocab 32000; indexed matrices 85; KV 18.000 MiB
Workers 4; tile target 4.000 MiB x2; cached reads, not physical SSD telemetry
Forward steps: 1; wall seconds: 0.041; forward token/s: 24.140
Logical model reads: 65.274 MiB; read calls 178; effective logical read MiB/s 1575.722
Sum read-call seconds (may overlap compute): 0.017; prefetch wait seconds 0.000; matrix compute seconds 0.009
Peak allocated weight/scale buffer capacities: 4.000 MiB (excludes KV, OS cache, runtime)
Async BOS validation PASS; max abs 0.000e+00; sync 0.041 s, async 0.035 s (not cold-cache controlled)
Forward steps: 1; wall seconds: 0.035; forward token/s: 28.978
Logical model reads: 65.274 MiB; read calls 178; effective logical read MiB/s 1891.507
Sum read-call seconds (may overlap compute): 0.017; prefetch wait seconds 0.003; matrix compute seconds 0.009
Peak allocated weight/scale buffer capacities: 8.000 MiB (excludes KV, OS cache, runtime)
Forward steps: 7; wall seconds: 0.233; forward token/s: 30.068
Logical model reads: 456.917 MiB; read calls 1246; effective logical read MiB/s 1962.629
Sum read-call seconds (may overlap compute): 0.114; prefetch wait seconds 0.013; matrix compute seconds 0.060
Completed streamed inference; no full weight bank allocated; no OS memory limit change.
Peak observed app usage (sampled between tiles): 55.551 MiB
After streaming and release: debugger not attached; usage 28.891 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## ssd49-normal-report.txt

```text
ConsoleGrid Advanced v0.49.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Before SSD streaming: debugger not attached; usage 32.371 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Model 65.347 MiB; layers 12; hidden 768; vocab 32000; indexed matrices 85; context 256; KV 18.000 MiB
Workers 8; generation tokens 32; prefetch ON; tile target 8.000 MiB; cached reads, not physical SSD telemetry
Forward steps: 1; wall seconds: 0.044; forward token/s: 22.693
Logical model reads: 65.274 MiB; read calls 174; effective logical read MiB/s 1481.240
Sum read-call seconds (may overlap compute): 0.020; prefetch wait seconds 0.000; matrix compute seconds 0.008
Peak allocated weight/scale buffer capacities: 8.000 MiB (excludes KV, OS cache, runtime)
Async BOS validation PASS; max abs 0.000e+00; sync 0.044 s, async 0.040 s (not cold-cache controlled)
Forward steps: 1; wall seconds: 0.040; forward token/s: 25.166
Logical model reads: 65.274 MiB; read calls 174; effective logical read MiB/s 1642.679
Sum read-call seconds (may overlap compute): 0.021; prefetch wait seconds 0.003; matrix compute seconds 0.008
Peak allocated weight/scale buffer capacities: 14.648 MiB (excludes KV, OS cache, runtime)
Forward steps: 31; wall seconds: 1.150; forward token/s: 26.968
Logical model reads: 2023.491 MiB; read calls 5394; effective logical read MiB/s 1760.306
Sum read-call seconds (may overlap compute): 0.590; prefetch wait seconds 0.045; matrix compute seconds 0.263
Completed streamed inference; no full weight bank allocated; no OS memory limit change.
Peak observed app usage (sampled between tiles): 68.648 MiB
After streaming and release: debugger not attached; usage 30.598 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## ssd50-normal-report-2.txt

```text
ConsoleGrid Advanced v0.50.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Before SSD streaming: debugger not attached; usage 33.082 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Requested backend GPU; threads 4; buffer MiB 8; tokens 16; context 0; prefetch ON (0 = automatic where applicable)
Model 65.347 MiB; layers 12; hidden 768; context 256; KV 18.000 MiB
CPU workers 4; requested generation tokens 16; tile MiB 8.000; prefetch ON; cached reads, not cold-cache controlled
Forward steps: 15; wall seconds: 0.540; forward token/s: 27.765
Logical model reads: 979.108 MiB; read calls 2610; effective logical read MiB/s 1812.311
Sum read-call seconds (may overlap compute): 0.252; prefetch wait seconds 0.009; matrix compute seconds 0.127
Peak allocated weight/scale buffer capacities: 14.648 MiB (excludes KV, OS cache, runtime)
CPU/GPU BOS validation PASS; max abs 0.000e+00; relative L2 0.000e+00
Forward steps: 15; wall seconds: 0.700; forward token/s: 21.417
Logical model reads: 979.108 MiB; read calls 2610; effective logical read MiB/s 1397.993
Sum read-call seconds (may overlap compute): 0.261; prefetch wait seconds 0.007; matrix compute seconds 0.278
Greedy sequence validation PASS; 16 identical tokens
Completed GPU streaming comparison; no whole weight bank; no OS limit change. Timing excludes setup and report writes.
Peak observed app usage (sampled between tiles): 77.582 MiB
After streaming and release: debugger not attached; usage 41.336 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## ssd50-normal-report.txt

```text
ConsoleGrid Advanced v0.50.0 | x64 | FP32/INT8/INT4
Build: Resources (optimized; no model packaged)
Debugger detected: NO
Before SSD streaming: debugger not attached; usage 30.684 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
Requested backend CPU; threads 0; buffer MiB 0; tokens 8; context 0; prefetch ON (0 = automatic where applicable)
Model 65.347 MiB; layers 12; hidden 768; vocab 32000; indexed matrices 85; context 256; KV 18.000 MiB
Workers 4; generation tokens 8; prefetch ON; tile target 4.000 MiB; cached reads, not physical SSD telemetry
Forward steps: 1; wall seconds: 0.059; forward token/s: 16.823
Logical model reads: 65.274 MiB; read calls 178; effective logical read MiB/s 1098.135
Sum read-call seconds (may overlap compute): 0.032; prefetch wait seconds 0.000; matrix compute seconds 0.009
Peak allocated weight/scale buffer capacities: 4.000 MiB (excludes KV, OS cache, runtime)
Async BOS validation PASS; max abs 0.000e+00; sync 0.059 s, async 0.037 s (not cold-cache controlled)
Forward steps: 1; wall seconds: 0.037; forward token/s: 26.770
Logical model reads: 65.274 MiB; read calls 178; effective logical read MiB/s 1747.374
Sum read-call seconds (may overlap compute): 0.018; prefetch wait seconds 0.002; matrix compute seconds 0.009
Peak allocated weight/scale buffer capacities: 8.000 MiB (excludes KV, OS cache, runtime)
Forward steps: 7; wall seconds: 0.251; forward token/s: 27.877
Logical model reads: 456.917 MiB; read calls 1246; effective logical read MiB/s 1819.632
Sum read-call seconds (may overlap compute): 0.118; prefetch wait seconds 0.008; matrix compute seconds 0.060
Completed streamed inference; no full weight bank allocated; no OS memory limit change.
Peak observed app usage (sampled between tiles): 59.598 MiB
After streaming and release: debugger not attached; usage 32.867 MiB; current limit 5120.000 MiB; expected limit 5120 MiB; pressure 0 (0 Low, 1 Medium, 2 High, 3 OverLimit)
```

## system-profile-debug-report.txt

```text
ConsoleGrid System Profiler v0.22.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: YES
Before profiling: debugger attached; usage 24.555 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
After profiling: debugger attached; usage 33.703 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## system-profile-normal-report(1).txt

```text
ConsoleGrid System Profiler v0.22.0 | x64 | FP32
Build: Profile (optimized)
Debugger detected: NO
Before profiling: debugger not attached; usage 23.066 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
OS-reported logical processor count: 8
CPUID vendor: AuthenticAMD
Shader model requested 0x66: OK (HRESULT 0x0); highest returned 0x64
Native16BitShaderOpsSupported: NO
App and DXGI budgets are not additive. No reservations, priority changes, large allocations or OS changes were made.
After profiling: debugger not attached; usage 32.387 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## tinyllm-compact-debug-report.txt

```text
ConsoleGrid TinyLLM Compact v0.28.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 25.777 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
After file read: debugger attached; usage 85.477 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
TinyStories 15M, real pretrained weights. CPU AVX2/FMA.
FP32 CPU 1 thread (reference)
Prefill: 146.126 tok/s; 75.277 ms
Decode: 142.309 tok/s; 442.698 ms; 63 forwards; 64 generated tokens
FP32 CPU persistent 4 workers
Teacher-forced logits: 27 positions; top-1 27/27; mean relative L2 0.000e+00; max 0.000e+00; max abs 0.000e+00
Prefill: 342.332 tok/s; 32.133 ms
Decode: 326.055 tok/s; 193.219 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: YES
FP32 CPU persistent 8 workers
Prefill: 312.790 tok/s; 35.167 ms
Decode: 295.415 tok/s; 213.259 ms; 63 forwards; 64 generated tokens
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 2.872e-02; max 1.114e-01; max abs 1.115e+00
Prefill: 372.439 tok/s; 29.535 ms
Decode: 359.230 tok/s; 175.375 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: NO
Prefill: 554.278 tok/s; 19.846 ms
Decode: 510.955 tok/s; 123.299 ms; 63 forwards; 64 generated tokens
Prefill: 618.370 tok/s; 17.789 ms
Decode: 580.520 tok/s; 108.523 ms; 63 forwards; 64 generated tokens
Prefill: 466.977 tok/s; 23.556 ms
Decode: 444.090 tok/s; 141.863 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 1 workers
Teacher-forced logits: 27 positions; top-1 24/27; mean relative L2 2.351e-01; max 6.383e-01; max abs 8.343e+00
Prefill: 599.078 tok/s; 18.362 ms
Decode: 552.189 tok/s; 114.091 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 2 workers
Prefill: 736.927 tok/s; 14.927 ms
Decode: 676.924 tok/s; 93.068 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 4 workers
Prefill: 832.559 tok/s; 13.212 ms
Decode: 749.788 tok/s; 84.024 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 8 workers
Prefill: 509.686 tok/s; 21.582 ms
Decode: 483.054 tok/s; 130.420 ms; 63 forwards; 64 generated tokens
Prefill: 751.098 tok/s; 14.645 ms
Decode: 679.086 tok/s; 92.772 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to CPU W4A8: YES
Prefill: 915.115 tok/s; 12.020 ms
Decode: 845.094 tok/s; 74.548 ms; 63 forwards; 64 generated tokens
Packed weights + scales + norms: 9.067 MiB; conversion 156.789 ms
CPU compact group32 workers: 1
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 1.279e-01; max 3.349e-01; max abs 5.832e+00
Prefill: 169.654 tok/s; 64.838 ms
Decode: 165.783 tok/s; 380.014 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 2
Prefill: 288.854 tok/s; 38.081 ms
Decode: 272.944 tok/s; 230.816 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 4
Prefill: 415.018 tok/s; 26.505 ms
Decode: 395.078 tok/s; 159.462 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 8
Prefill: 357.270 tok/s; 30.789 ms
Decode: 342.069 tok/s; 184.173 ms; 63 forwards; 64 generated tokens
Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.
Peak observed app usage (sampled between tokens): 180.578 MiB
After inference and release: debugger attached; usage 39.273 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## tinyllm-debug-report.txt

```text
ConsoleGrid TinyLLM v0.26.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 27.684 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
After file read: debugger attached; usage 87.320 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
Model: TinyStories 15M / karpathy/tinyllamas / legacy FP32
Prefill: 11 tokens; 150.137 ms; 73.266 tok/s
Decode throughput: 71.839 forward tokens/s (includes greedy selection and text decode; first token produced by prefill)
Stop: 64-token cap
Prefill: 11 tokens; 67.823 ms; 162.186 tok/s
Decode throughput: 158.703 forward tokens/s (includes greedy selection and text decode; first token produced by prefill)
Peak observed app usage (sampled between tokens): 154.812 MiB
After inference and release: debugger attached; usage 28.586 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## tinyllm-normal-report.txt

```text
ConsoleGrid TinyLLM v0.26.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before model loading: debugger not attached; usage 26.316 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
After file read: debugger not attached; usage 86.148 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
Model: TinyStories 15M / karpathy/tinyllamas / legacy FP32
Prefill: 11 tokens; 150.688 ms; 72.998 tok/s
Decode throughput: 70.960 forward tokens/s (includes greedy selection and text decode; first token produced by prefill)
Stop: 64-token cap
Prefill: 11 tokens; 67.285 ms; 163.483 tok/s
Decode throughput: 159.390 forward tokens/s (includes greedy selection and text decode; first token produced by prefill)
Peak observed app usage (sampled between tokens): 153.707 MiB
After inference and release: debugger not attached; usage 30.629 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## tinyllm-quant-debug-report.txt

```text
ConsoleGrid TinyLLM Quant v0.27.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 25.949 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
After file read: debugger attached; usage 85.641 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
TinyStories 15M, real pretrained weights. CPU AVX2/FMA.
FP32 CPU 1 thread (reference)
Prefill: 149.339 tok/s; 73.658 ms
Decode: 144.599 tok/s; 435.689 ms; 63 forwards; 64 generated tokens
FP32 CPU persistent 4 workers
Teacher-forced logits: 27 positions; top-1 27/27; mean relative L2 0.000e+00; max 0.000e+00; max abs 0.000e+00
Prefill: 353.352 tok/s; 31.130 ms
Decode: 332.871 tok/s; 189.262 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: YES
FP32 CPU persistent 8 workers
Prefill: 314.501 tok/s; 34.976 ms
Decode: 301.393 tok/s; 209.029 ms; 63 forwards; 64 generated tokens
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 2.872e-02; max 1.114e-01; max abs 1.115e+00
Prefill: 376.609 tok/s; 29.208 ms
Decode: 360.418 tok/s; 174.797 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: NO
Prefill: 486.277 tok/s; 22.621 ms
Decode: 449.582 tok/s; 140.130 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 1 workers
Teacher-forced logits: 27 positions; top-1 24/27; mean relative L2 2.351e-01; max 6.383e-01; max abs 8.343e+00
Prefill: 601.454 tok/s; 18.289 ms
Decode: 553.485 tok/s; 113.824 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 8 workers
Prefill: 526.090 tok/s; 20.909 ms
Decode: 489.595 tok/s; 128.678 ms; 63 forwards; 64 generated tokens
Prefill: 477.783 tok/s; 23.023 ms
Decode: 442.422 tok/s; 142.398 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to CPU W4A8: YES
Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.
Peak observed app usage (sampled between tokens): 171.883 MiB
After inference and release: debugger attached; usage 40.941 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## tinyllm-quant-normal-report.txt

```text
ConsoleGrid TinyLLM Quant v0.27.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before model loading: debugger not attached; usage 24.641 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
After file read: debugger not attached; usage 84.234 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
TinyStories 15M, real pretrained weights. CPU AVX2/FMA.
FP32 CPU 1 thread (reference)
Prefill: 148.847 tok/s; 73.901 ms
Decode: 145.559 tok/s; 432.815 ms; 63 forwards; 64 generated tokens
FP32 CPU persistent 4 workers
Teacher-forced logits: 27 positions; top-1 27/27; mean relative L2 0.000e+00; max 0.000e+00; max abs 0.000e+00
Prefill: 351.936 tok/s; 31.256 ms
Decode: 331.311 tok/s; 190.154 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: YES
FP32 CPU persistent 8 workers
Prefill: 315.643 tok/s; 34.849 ms
Decode: 303.259 tok/s; 207.743 ms; 63 forwards; 64 generated tokens
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 2.872e-02; max 1.114e-01; max abs 1.115e+00
Prefill: 385.119 tok/s; 28.563 ms
Decode: 363.422 tok/s; 173.352 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: NO
Prefill: 480.511 tok/s; 22.892 ms
Decode: 450.504 tok/s; 139.843 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 1 workers
Teacher-forced logits: 27 positions; top-1 24/27; mean relative L2 2.351e-01; max 6.383e-01; max abs 8.343e+00
Prefill: 603.481 tok/s; 18.228 ms
Decode: 554.100 tok/s; 113.698 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 8 workers
Prefill: 533.740 tok/s; 20.609 ms
Decode: 493.724 tok/s; 127.602 ms; 63 forwards; 64 generated tokens
Prefill: 471.265 tok/s; 23.341 ms
Decode: 449.108 tok/s; 140.278 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to CPU W4A8: YES
Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.
Peak observed app usage (sampled between tokens): 170.832 MiB
After inference and release: debugger not attached; usage 39.848 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```

## tinyllm-reduced-debug-report.txt

```text
ConsoleGrid TinyLLM Reduced v0.29.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: YES
Before model loading: debugger attached; usage 26.586 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
After file read: debugger attached; usage 86.227 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
TinyStories 15M, real pretrained weights. CPU AVX2/FMA.
FP32 CPU 1 thread (reference)
Prefill: 147.310 tok/s; 74.672 ms
Decode: 144.238 tok/s; 436.778 ms; 63 forwards; 64 generated tokens
FP32 CPU persistent 4 workers
Teacher-forced logits: 27 positions; top-1 27/27; mean relative L2 0.000e+00; max 0.000e+00; max abs 0.000e+00
Prefill: 313.473 tok/s; 35.091 ms
Decode: 310.029 tok/s; 203.207 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: YES
FP32 CPU persistent 8 workers
Prefill: 308.554 tok/s; 35.650 ms
Decode: 299.493 tok/s; 210.355 ms; 63 forwards; 64 generated tokens
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 2.872e-02; max 1.114e-01; max abs 1.115e+00
Prefill: 364.026 tok/s; 30.218 ms
Decode: 348.965 tok/s; 180.534 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: NO
Prefill: 555.998 tok/s; 19.784 ms
Decode: 520.020 tok/s; 121.149 ms; 63 forwards; 64 generated tokens
Prefill: 625.213 tok/s; 17.594 ms
Decode: 581.818 tok/s; 108.281 ms; 63 forwards; 64 generated tokens
Prefill: 467.964 tok/s; 23.506 ms
Decode: 439.978 tok/s; 143.189 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 1 workers
Teacher-forced logits: 27 positions; top-1 24/27; mean relative L2 2.351e-01; max 6.383e-01; max abs 8.343e+00
Prefill: 585.175 tok/s; 18.798 ms
Decode: 543.863 tok/s; 115.838 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 2 workers
Prefill: 781.248 tok/s; 14.080 ms
Decode: 712.669 tok/s; 88.400 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 4 workers
Prefill: 825.054 tok/s; 13.332 ms
Decode: 746.584 tok/s; 84.384 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 8 workers
Prefill: 508.479 tok/s; 21.633 ms
Decode: 480.234 tok/s; 131.186 ms; 63 forwards; 64 generated tokens
Prefill: 748.301 tok/s; 14.700 ms
Decode: 702.726 tok/s; 89.651 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to CPU W4A8: YES
Prefill: 923.529 tok/s; 11.911 ms
Decode: 857.005 tok/s; 73.512 ms; 63 forwards; 64 generated tokens
Prefill: 879.284 tok/s; 12.510 ms
Decode: 795.005 tok/s; 79.245 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to same CPU quantization: YES
Prefill: 878.274 tok/s; 12.525 ms
Decode: 831.198 tok/s; 75.794 ms; 63 forwards; 64 generated tokens
Prefill: 767.374 tok/s; 14.335 ms
Decode: 715.905 tok/s; 88.000 ms; 63 forwards; 64 generated tokens
Packed weights + scales + norms: 9.067 MiB; conversion 149.778 ms
CPU compact group32 workers: 1
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 1.279e-01; max 3.349e-01; max abs 5.832e+00
Prefill: 377.145 tok/s; 29.167 ms
Decode: 361.873 tok/s; 174.094 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 2
Prefill: 541.607 tok/s; 20.310 ms
Decode: 516.410 tok/s; 121.996 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 4
Prefill: 629.476 tok/s; 17.475 ms
Decode: 580.398 tok/s; 108.546 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 8
Prefill: 458.966 tok/s; 23.967 ms
Decode: 437.961 tok/s; 143.848 ms; 63 forwards; 64 generated tokens
Prefill: 659.729 tok/s; 16.674 ms
Decode: 618.834 tok/s; 101.804 ms; 63 forwards; 64 generated tokens
Prefill: 730.828 tok/s; 15.051 ms
Decode: 675.988 tok/s; 93.197 ms; 63 forwards; 64 generated tokens
Prefill: 670.834 tok/s; 16.398 ms
Decode: 619.626 tok/s; 101.674 ms; 63 forwards; 64 generated tokens
Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.
Peak observed app usage (sampled between tokens): 180.188 MiB
After inference and release: debugger attached; usage 42.504 MiB; current limit 3168.000 MiB; expected limit 1024 MiB
```

## tinyllm-reduced-normal-report.txt

```text
ConsoleGrid TinyLLM Reduced v0.29.0 | x64 | FP32/INT8/INT4
Build: Profile (optimized)
Debugger detected: NO
Before model loading: debugger not attached; usage 24.547 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
After file read: debugger not attached; usage 84.180 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
TinyStories 15M, real pretrained weights. CPU AVX2/FMA.
FP32 CPU 1 thread (reference)
Prefill: 143.827 tok/s; 76.481 ms
Decode: 142.943 tok/s; 440.736 ms; 63 forwards; 64 generated tokens
FP32 CPU persistent 4 workers
Teacher-forced logits: 27 positions; top-1 27/27; mean relative L2 0.000e+00; max 0.000e+00; max abs 0.000e+00
Prefill: 339.862 tok/s; 32.366 ms
Decode: 325.182 tok/s; 193.738 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: YES
FP32 CPU persistent 8 workers
Prefill: 310.636 tok/s; 35.411 ms
Decode: 297.986 tok/s; 211.419 ms; 63 forwards; 64 generated tokens
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 2.872e-02; max 1.114e-01; max abs 1.115e+00
Prefill: 377.631 tok/s; 29.129 ms
Decode: 359.360 tok/s; 175.312 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to FP32: NO
Prefill: 565.107 tok/s; 19.465 ms
Decode: 531.694 tok/s; 118.489 ms; 63 forwards; 64 generated tokens
Prefill: 618.735 tok/s; 17.778 ms
Decode: 581.477 tok/s; 108.345 ms; 63 forwards; 64 generated tokens
Prefill: 479.712 tok/s; 22.930 ms
Decode: 441.026 tok/s; 142.849 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 1 workers
Teacher-forced logits: 27 positions; top-1 24/27; mean relative L2 2.351e-01; max 6.383e-01; max abs 8.343e+00
Prefill: 604.445 tok/s; 18.199 ms
Decode: 564.080 tok/s; 111.686 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 2 workers
Prefill: 773.494 tok/s; 14.221 ms
Decode: 695.859 tok/s; 90.536 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 4 workers
Prefill: 854.050 tok/s; 12.880 ms
Decode: 758.872 tok/s; 83.018 ms; 63 forwards; 64 generated tokens
CPU W4A8 persistent 8 workers
Prefill: 510.949 tok/s; 21.529 ms
Decode: 484.141 tok/s; 130.127 ms; 63 forwards; 64 generated tokens
Prefill: 760.985 tok/s; 14.455 ms
Decode: 702.451 tok/s; 89.686 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to CPU W4A8: YES
Prefill: 924.710 tok/s; 11.896 ms
Decode: 887.010 tok/s; 71.025 ms; 63 forwards; 64 generated tokens
Prefill: 869.988 tok/s; 12.644 ms
Decode: 786.836 tok/s; 80.067 ms; 63 forwards; 64 generated tokens
Greedy sequence identical to same CPU quantization: YES
Prefill: 901.166 tok/s; 12.206 ms
Decode: 826.224 tok/s; 76.251 ms; 63 forwards; 64 generated tokens
Prefill: 755.911 tok/s; 14.552 ms
Decode: 714.490 tok/s; 88.175 ms; 63 forwards; 64 generated tokens
Packed weights + scales + norms: 9.067 MiB; conversion 151.889 ms
CPU compact group32 workers: 1
Teacher-forced logits: 27 positions; top-1 26/27; mean relative L2 1.279e-01; max 3.349e-01; max abs 5.832e+00
Prefill: 373.127 tok/s; 29.481 ms
Decode: 355.804 tok/s; 177.064 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 2
Prefill: 538.383 tok/s; 20.432 ms
Decode: 504.071 tok/s; 124.982 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 4
Prefill: 618.949 tok/s; 17.772 ms
Decode: 576.537 tok/s; 109.273 ms; 63 forwards; 64 generated tokens
CPU compact group32 workers: 8
Prefill: 462.933 tok/s; 23.762 ms
Decode: 434.469 tok/s; 145.005 ms; 63 forwards; 64 generated tokens
Prefill: 659.036 tok/s; 16.691 ms
Decode: 603.531 tok/s; 104.386 ms; 63 forwards; 64 generated tokens
Prefill: 716.078 tok/s; 15.361 ms
Decode: 647.335 tok/s; 97.322 ms; 63 forwards; 64 generated tokens
Prefill: 669.961 tok/s; 16.419 ms
Decode: 623.405 tok/s; 101.058 ms; 63 forwards; 64 generated tokens
Timing: wall clock forward tokens/s, same prompt, greedy; excludes model load, quantization and validation. Quality diagnostics are one fixed trajectory, not general model accuracy.
Peak observed app usage (sampled between tokens): 178.578 MiB
After inference and release: debugger not attached; usage 41.223 MiB; current limit 1024.000 MiB; expected limit 1024 MiB
```
