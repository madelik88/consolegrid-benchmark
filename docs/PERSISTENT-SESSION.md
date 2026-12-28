# ConsoleGrid 0.7.0 preview — persistent session

The 0.6.0 A/B test on one Xbox Series X at 1024², 32 layers:
baseline 161.889 ms GPU / 424.485 GFLOP/s; blocked 96.169 ms /
714.570 GFLOP/s, both max absolute error zero. Single paired runs, no
reproducibility claim. End-to-end remote 861.212 vs 992.945 ms, respectively.
The blocked shader is unchanged in this release.

## Test

Install signed 0.7.0 APPX over the earlier version using Xbox Device Portal.
In the Mac terminal in the extracted ZIP folder:
```bash
python3 persistent_benchmark.py --bind 192.168.0.79 --size 1024 --layers 32 --jobs 24 --remote-jobs 2
```
Wait for fresh one-time code, enter Mac IP and code and choose
**Run persistent GPU session**. Save persistent-benchmark-report.txt.
Repeat with 1, 2, 3 remote jobs and 24 total, at least three repeats each.
For a dedicated session diagnostic use 4 total jobs and 4 remote jobs
(no local concurrent jobs). No ports exposed outside trusted LAN.

## Method

The app creates a single D3D12 device, queue, pipeline, descriptor setup,
timestamp heap and reusable GPU buffers for up to 8 jobs. One weight
matrix uploaded and retained in default heap throughout the connection.
Each task uploads its distinct full input and returns full output; no
weights sent again. Each job is fence-synchronized. After each completed
ExecuteCommandLists, D3D12 buffer state decays to COMMON as documented
(https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12).
Temporary memory released when session ends. No reuse across connections.
Up to 1024², 32 layers, 8 remote jobs, app memory check >=128 MiB,
60-second Xbox watchdog, 45-second host session deadline.
Fixed assignment (not adaptive). Max 32 independent total jobs.
Same Mac Accelerate backend and data for all-Mac median of three trials,
then concurrent Mac + Xbox session. Every output validated against all-Mac
reference (absolute tolerance 0.001). Excludes input generation, pairing,
packing, validation; includes one-time setup, transfer and output allocation.
Per-job GPU timestamps separate from request/result wall times.
Payload reduction counts matrix bytes only, not wire overhead or measured
time savings: 4 remote jobs send 9 matrices vs 12, 25% fewer bytes.
The new HLSL kernel is unchanged; session tests cannot establish 1 TFLOP/s
or imply a speedup over the Mac. No INT8 or network security redesign.
The private pairing code is one-time, unencrypted, trusted LAN only.

Protocol: CGP1 + 8 digits, server OKAY, little-endian uint32 n/layers/jobs,
weight matrix, RDY1 + uint64 setup microseconds; per job full input then
PJB1 + uint32 ordered index + uint64 submit/total/GPU microseconds and
full output. Host PASS only after validation of all outputs. A failed
validation closes session without PASS. Local tests use a simulated peer
for multiple jobs, wrong index, pairing, limits and corrupted outputs,
not actual shader/device execution. Hardware execution pending.
