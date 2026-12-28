# Grouped Monte Carlo 0.10.0 preview

Install signed APPX and run on Mac:
```bash
python3 monte_group.py --bind 192.168.0.79 --samples 67108864 --jobs 8 --batches 4 --threads 8 --trials 7
```
Enter the one-time pairing code and press **Run grouped Monte Carlo** on Xbox.
Use current private IPv4. Apple Command Line Tools required.
Four repeated logical batches per group; same deterministic seeds within each
batch. Total group 2,147,483,648 sample evaluations, NOT unique independent
samples. Up to eight batches, each at most eight jobs. One command list,
GPU fence and network request/result per group; persistent GPU resources
and shared host executor. Mac computes its partition concurrently.
The existing HLSL kernel is unchanged; no claim of GPU/network overlap.
Readback capacity is 2 MiB maximum. GPU queries encompass group copies.
The CGC3 protocol negotiates rounds and batches (uint32 each), then per-round
request n, jobs, seed and MC03 header as in MC01, followed by batches*jobs
uint32 counts in batch-major order. Every count validated before PASS.
Private LAN, unencrypted, 60s socket watchdog, 15s fence timeout.
Calibration and measurement are separate: two trials per split then seven
selected warm trials; fourteen all-Mac trials bracket the session. Report
cold group, raw timings, throughput, median ratio; baseline evaluates the
same repeated group and uses identical per-job C++ code. Compare --batches 1
and --batches 4 (independent sessions) to quantify group benefit.
No AI inference benchmark, statistical PRNG validation, or 3x speedup guarantee.
v0.9.0 observed warm 2.6808x in one session (7 warm hybrid trials; 144/144 counts).
Console test for v0.10.0 remains pending.
