# ConsoleGrid 0.3.1 preview — first remote GPU GEMM

This is a fixed FP32 square matrix multiplication, not a remote shell, AI model or general task scheduler. Xbox initiates the connection. Use only a trusted private network, never forward ports, and do not send confidential matrices. The single-session pairing code is unencrypted and gates the session, not production authentication.

1. Extract the GitHub Actions artifact and install the new development APPX on Xbox through Device Portal. Run the normal benchmark once.
2. On the Mac, open Terminal in the extracted artifact folder. Find the Mac IPv4 using `ipconfig getifaddr en0` or Settings > Wi-Fi > Details > TCP/IP. Run:
   ```sh
   python3 remote_gemm.py --bind YOUR_MAC_IPV4 --size 512
   ```
   Choose 128, 256, 512, or 1024. The Mac computes its local reference before listening. The helper uses macOS Accelerate if accessible; otherwise sizes 128/256 use a clearly labelled slower Python reference. This path requires no additional Python packages.
3. Enter the Mac IP and eight-digit code on the Xbox. Choose **Run remote GEMM**, not Run LAN test. There is a 180-second accept window. The Mac closes after one session. Xbox watchdog: 60 seconds, Mac session deadline: 40 seconds. No credentials or external internet required.
4. The Mac sends two FP32 matrices and receives the full output. The Xbox uses D3D12 on a non-software adapter and the existing cs_5_1 compute shader. The Mac checks every element against the local reference; mismatch or non-finite output fails. PASS on Xbox means the Mac acknowledged full validation. No PASS means inspect both screens.
5. The Mac saves `remote-gemm-report.txt` in the current folder. Xbox saves its own report in LocalState (best effort). Send the report, not the pairing code.

Reported time scopes: local Mac GEMM (median five Accelerate runs after warm-up, or one portable Python reference); GPU dispatch+wait; Xbox GPU setup/upload/dispatch/readback; Mac request+result wall time (not including pairing, initial packing or validation). These scopes are not identical; end-to-end remote versus local compute is the practical comparison for this job. Remote/local ratio below 1 is favorable. Cold GPU setup and network transfer are included in remote wall time, so slower remote execution is expected at these sizes and still scientifically useful. No inference or speedup is promised.

Protocol: 12-byte CGM1 + decimal code from Xbox; 4-byte OKAY from Mac; uint32 little-endian n; 2*n*n finite FP32 inputs in [-8,8]; result header RES1 + uint32 n + 2 uint64 microsecond timings; n*n FP32 output; Mac PASS after full validation. Single bounded job, no arbitrary commands, no session persistence. Xbox requires at least 128 MiB of OS-reported headroom before allocation. No internet exposure. Remote benchmark currently untested on actual Xbox.

0.3.1 retry patch: dedicated LAN and remote button handlers, explicit mode/code rejection, bounded 64 KiB transfer chunks, and Xbox stage-labelled failures. Original 0.3.0 field run was rejected at pairing; root cause (mode vs code) was not distinguished by its original logs. Retry on actual devices is required.
