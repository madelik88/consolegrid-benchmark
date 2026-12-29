# ConsoleGrid 0.6.0 preview — register-blocked FP32 GPU experiment

Actual one-device baseline, 1024 x 1024 matrices, 32 dense/ReLU layers:
v0.4.0 resident GPU timestamp 161.888 ms, 424.488 GEMM GFLOP/s,
full output max absolute error 0. v0.5.0 preview A: 24 independent jobs,
all Mac 1148.442 ms vs Mac + Xbox 1123.847 ms (1.0219x, single hybrid
trial), all 24 outputs validated. These are measurements from user screen
captures; no repeatability claim.

## What changed

Baseline remains exactly the original 16x16 tile, 256 threads and one output
per thread. Experimental cs_5_1 shader uses 32x32 output tiles, K tile 16,
8x8 threads, four rows x four columns per thread, 4 KiB group shared storage,
and sixteen FP32 accumulators per lane. All threads reach both barriers;
dispatch uses matching block width. Fewer group workgroups and reused
operands may improve throughput; register pressure or resource limits may
reduce performance. Native FP16/INT8 not used, no API or resource bypass.

## A/B experiment
Install signed 0.6.0 APPX in Xbox Developer Mode using Device Portal.
On Mac, extract the package, open Terminal in that folder, then:
```bash
python3 resident_gemm.py --bind 192.168.0.79 --size 1024 --layers 32 --kernel baseline
```
Use fresh one-time code and **Run resident layers** on Xbox.
Next:
```bash
python3 resident_gemm.py --bind 192.168.0.79 --size 1024 --layers 32 --kernel blocked
```
Use fresh code and **Run blocked GPU layers**. Repeat alternating kernels
at least 3 times (same size, layer count, foreground app and power state).
Record GPU timestamp and GEMM GFLOP/s and all PASS results; compare median
GPU timestamp (not end-to-end network). Baseline and blocked reports saved
separately. Also test 128/4 and 512/16. Use current Mac IP if changed.
Pairing uses CGR1 for baseline and CGT1 for blocked and rejects wrong mode;
result protocol is unchanged, and the original Mac helper can still access
baseline. Private trusted LAN only, no confidential data.

CPU-side tests verify workgroup coordinate coverage, a small simulated
register-blocked GEMM, and blocked wire protocol / wrong-mode rejection.
They do not execute HLSL on the Xbox. Windows CI compiles and packages the
shader; successful compilation is not hardware validation. No performance
gain is assumed. Across-job persistence and adaptive assignment remain
future work, as does investigating actual supported INT8 operations.
