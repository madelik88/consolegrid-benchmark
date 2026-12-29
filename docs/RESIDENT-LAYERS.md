# ConsoleGrid 0.4.0 preview — resident dense/ReLU chain

## Baseline on one real retail Xbox Series X and MacBook Air M3

v0.3.1 preview single GEMM full validation max absolute error 0 for both runs:

| Matrix | Mac Accelerate local | Xbox dispatch+wait | Xbox setup/upload/dispatch/readback | Remote request+result | Payload |
|---|---:|---:|---:|---:|---:|
| 512² | 0.167 ms | 0.788 ms | 36.062 ms | 243.210 ms | 3 MiB |
| 1024² | 1.405 ms | 5.212 ms | 14.031 ms | 611.359 ms | 12 MiB |

Single reported remote/local ratios 1458.529x and 434.976x respectively (lower is better). These are one measurement per size; no speedup established.

## New experiment

Fixed synthetic recurrent dense layers: X[i+1] = max(0, X[i] W), reusing one dense bounded weight matrix. Not a trained neural network. A single D3D12 device, pipeline and command list per remote job. Initial matrices are uploaded once, ping/pong intermediate buffers stay in GPU memory across layers, and only the final output is copied back. This is persistence *within a job*, not across connections. Mac compares every output element with a local implementation. No concurrent independent workload scheduler yet.

1. Extract the artifact and install the new APPX. Open the artifact folder in Terminal on your Mac.
2. Run `python3 resident_gemm.py --bind YOUR_MAC_IPV4 --size 512 --layers 16`.
3. On Xbox enter IP/code and select **Run resident layers**, not one of the other modes. One-time code not encrypted; use only your trusted LAN. Do not expose ports or send confidential data.
4. Save the Mac report `resident-gemm-report.txt`. Xbox writes its own local report (best effort). Repeat with layers 1, 4, 8, 16, 32; supported sizes 128/256/512/1024. Mac uses Apple Accelerate GEMM + vDSP threshold when available; the portable fallback is limited to 128 and <=8 layers. For each experiment restart the helper for a fresh code.
5. The host compares median five local chains against end-to-end remote request+result, and separately reports Xbox submit+wait (including GPU copies), GPU timestamp for resident chain when available, and setup/submit/readback. No speedup guaranteed. Payload is 3 FP32 matrices once regardless of layer count, versus a hypothetical full remote roundtrip per layer; this is a byte-count comparison, not a measured sequential baseline.

Protocol: Xbox CGR1+8 digits; Mac OKAY; two little-endian uint32 fields n/layers followed by two FP32 matrices; Xbox RSL1 + n/layers + uint64 submit,total,gpu microseconds (gpu=0 unavailable) + final matrix; Mac PASS only after validation. Inputs bounded, weights nonnegative with bounded row and column sums. Requires 128 MiB app headroom. One job/session only.

Apple API reference: https://developer.apple.com/documentation/accelerate/vdsp_vthr?language=objc
