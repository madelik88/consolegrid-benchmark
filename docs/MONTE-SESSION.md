# Persistent Monte Carlo 0.9.0 (preview)
Install signed APPX and keep the app foreground. Run on Mac:
```bash
python3 monte_session.py --bind 192.168.0.79 --samples 67108864 --jobs 8 --threads 8 --trials 7
```
Enter fresh code on Xbox and select **Run persistent Monte Carlo**.
Use the actual private IPv4 address. C++ compiler required (Apple Command Line Tools).
Same seed and workload each round; no claim of independent samples or model inference.
The Mac measures seven local trials before and seven after the session. The first
GPU batch is reported separately (cold setup). The tool tries 4,5,6,7,8 remote jobs
for eight total jobs, twice per split in forward/reverse order. It selects the
lowest calibration median and measures seven separate validation trials. Raw
timings, min/max, local drift and median ratio are reported. Calibration is not
included in the reported warm speedup; repeat the entire experiment independently.
Use --remote-jobs 6 to fix the split. Full output saved to monte-session-report.txt.
Exact per-job aggregate counts validated against native reference every batch.

Protocol CGC2 + eight digits / OKAY, uint32 round count (1..32), then the existing
MC01 batch request/result framing and PASS acknowledgement for each batch.
Little endian. Connection is private-LAN only, unencrypted, bounded by 60-second
watchdog and GPU fence timeout. No arbitrary commands. The GPU device, queue,
allocator, command list, fence, pipeline, fixed-capacity UAV/readback and timestamp
resources survive all batches within one session, then are released. Every batch
waits before buffer reuse; UAV restored to writable after each copy.
No claim of 3x speedup until hardware measurements. Prior 0.8.0 single runs showed
0.8537x and 2.0184x with different splits and setup costs. These are not controlled
repeated comparisons and are not directly comparable with GEMM throughput.
