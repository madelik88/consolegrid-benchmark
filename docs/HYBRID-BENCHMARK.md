# ConsoleGrid 0.5.0 preview A — independent hybrid benchmark

**No new Xbox install required**: use ConsoleGrid 0.4.0 preview, already
validated on retail Xbox Series X in Developer Mode. This is the first
host-only experimental milestone of 0.5.0, not a new APPX.

## Real-hardware baseline (user screen captures, 2026-12-28)

| Resident chain | All-Mac compute | Xbox GPU timestamp | Xbox GPU GEMM GFLOP/s | Remote request/result | Max abs error |
|---|---:|---:|---:|---:|---:|
| 512², 16 layers | 2.937 ms | 10.971 ms | 391.484 | 250.057 ms | 0 |
| 1024², 32 layers | 47.276 ms | 161.888 ms | 424.488 | 783.076 ms | 0 |

Single measurements per shape; not equivalent tasks across rows.
The 1024² run transferred 12 MiB once, instead of a hypothetical
384 MiB if all three matrices were sent for each of 32 layers.
Both reported PASS. No end-to-end speedup has been established.

## Quick start (Mac M3, same trusted private network)

1. Extract the Mac helper ZIP and open Terminal in its folder.
2. Run `python3 hybrid_benchmark.py --bind 192.168.0.79 --size 1024 --layers 32 --jobs 24` (replace IP if it changed).
3. Wait until the helper prints a fresh pairing code. Enter it and the
   Mac address in the existing Xbox 0.4.0 app, then choose **Run resident layers**.
4. Save `hybrid-benchmark-report.txt`; repeat at least three times with
   fresh codes, ideally with the Mac plugged in and other heavy apps closed.
   Test `--jobs 16`, `--jobs 24`, `--jobs 32`.
5. Compare hybrid speedup (all-Mac elapsed / hybrid elapsed). Values above
   1 are faster; below 1 are slower. A modest gain may be lost in run-to-run
   variability. No need to install or change firewall settings if v0.4 works.
   Use only a trusted private LAN; the one-time pairing protocol is not encrypted.

## Method and limitations

Each task computes the same number of FP32 dense/ReLU layers for a different
deterministic input using the same fixed weight matrix. The baseline uses
Apple Accelerate cblas_sgemm + vDSP_vthr for ALL tasks, with one warmup and
three timed runs (median). The hybrid uses the identical local engine for
N-1 tasks and the existing Xbox resident protocol for task 0 in a separate
thread. One Xbox job per connection, fixed assignment; no autonomous network
discovery. Input generation, remote packing, pairing and numerical checking
are excluded from both timing intervals. Remote result transport and thread
startup are included in hybrid makespan. Output allocation is included.
All output elements of all hybrid jobs are compared to the all-Mac reference
with the existing absolute error tolerance of 0.001 and finite-value checks.
GPU timestamps are provided separately; overlapped time measures concurrent
work intervals including network, not proof both compute units were busy
during every overlapping microsecond. The remote task must finish before
validation completes and the Xbox receives PASS.

The 24-job default is based on the observed approximately 16.6x single-job
request/local ratio at 1024²/32; not an optimized scheduler. The maximum is
32 jobs, size <=1024, layers <=32. Memory allocation is bounded; 32 square
1024 FP32 inputs plus expected and transient outputs may use several hundred MiB.
The Mac engine requires macOS Accelerate; no external Python packages needed.

Portable tests exercise input generation, pairing, overlapping independent
jobs using a simulated peer, invalid headers, and result rejection. They do
not measure real GPU performance or execute Apple's Accelerate on Linux.
Version 0.5.0 next stages: measure and tune task assignment, reuse weights
across connections/jobs (currently only resident within one job), optimize
HLSL and validate new APPX. The current milestone does not implement these yet.
