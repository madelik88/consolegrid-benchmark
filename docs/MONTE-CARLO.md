# ConsoleGrid 0.8.0 preview — compact integer Monte Carlo

Previous v0.7.0 persistent matrix experiment (one retail Series X, 24 jobs,
22 Mac/2 Xbox): median local 1148.614 ms, hybrid 1585.595 ms (0.7244x),
24/24 valid, two GPU rates 710.183 and 709.582 GEMM GFLOP/s. The wire cost
remains dominant for large matrix inputs/outputs. This milestone changes
the workload, not the measured FP32 peak or shader optimizations.

## Experiment
Each GPU thread generates 64 deterministic pseudo-random pairs, tests
whether x²+y² is within a quarter disk on a discrete 15-bit integer grid,
reduces counts per group of 128, and returns one aggregate exact count per
job. Eight jobs maximum, each up to 2^26 samples. Counter hash is a fixed
32-bit wrapping integer mix, not cryptographic or a validated independent
scientific PRNG. The approximation to pi is a demonstration on a finite
grid, not a proof of statistical quality. The C++ reference uses identical
uint32 arithmetic and optimized multithread code, compiled locally with
-O3. Validation compares *all per-job aggregate counts exactly*, not every
individual sample. GPU timestamps include GPU-side readback copies.
Benchmark measures samples/s, not FLOP/s or model inference throughput.
No GPU access bypass, no arbitrary code, no data exfiltration.

## Run
Install signed 0.8.0 APPX via Xbox Device Portal. In Mac Terminal in the
extracted artifact directory run:
```bash
python3 monte_benchmark.py --bind 192.168.0.79 --samples 67108864 --jobs 8 --remote-jobs 4 --threads 8
```
If clang++ is unavailable, install Apple's Command Line Tools via
`xcode-select --install`, then rerun. No Python dependencies. Use current
Mac private IPv4 if changed. After three all-Mac trials, a fresh code is
displayed. Enter it and select **Run Monte Carlo GPU**. Save
monte-carlo-report.txt. Repeat three or more independent trials; test
different allocations (2, 4, 6 remote jobs) and threads (4, 8). For a fast
smoke test use --samples 1048576 --jobs 2 --remote-jobs 1.
For GPU-only compare --jobs 4 --remote-jobs 4 with all-Mac baseline.

The Xbox performs its entire batch in one device/pipeline and one
command list. Only sample count, number of jobs and seed are sent in the
request (12 bytes); results include a 40-byte timing/header and 4 bytes per
aggregate count. Four remote jobs = 68 application bytes excluding pairing,
ACK and TCP overhead. Per-job seeds are spaced 2^28 apart, with counter
ranges <=2^27; no overlap within the bounded batch. Mac local jobs execute
concurrently with Xbox request and response. Baseline is median of three
all-native-Mac trials, with small untimed warmup; hybrid one measured run.
Both include CPU thread launches/output allocation; hybrid includes
GPU device/pipeline creation, transport and GPU output reduction, but
exclude native library compilation, pairing and final result validation.
No speedup guaranteed. App still checks 128 MiB memory headroom, 15-second
GPU fence wait, 60s socket watchdog. Use only a trusted private LAN:
one-time pairing code is unencrypted.

Protocol CGC1+8 digits / OKAY, little endian uint32 samples,jobs,seed,
MC01+samples,jobs,seed+uint64 submit,total,GPU microseconds+jobs uint32
counts. Host sends PASS only if all GPU and local aggregate counts match
native baseline. Unit tests compare native library against scalar Python,
verify sample mapping and simulate wire protocol. They do not execute HLSL
on Xbox. New hardware test remains pending.
