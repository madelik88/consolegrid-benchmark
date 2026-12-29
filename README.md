# ConsoleGrid Benchmark v0.18.0 preview

A native C++/CX Universal Windows Platform (x64) experimental benchmarking application for retail Xbox Series X|S in Developer Mode. MIT licensed source. No GDK, jailbreak, or arbitrary remote execution service. A small trained MLP is bundled for the optional inference mode. Optional private-LAN echo test uses standard UWP networking.

**Status:** v0.4.0 resident chains validated on one retail Xbox Series X (424.488 GEMM GFLOP/s at 1024² / 32 layers). v0.5.0 preview A hybrid benchmark passed 24/24 outputs and measured a single 1.0219x speedup; reproducibility not established. v0.6.0 adds a register-blocked FP32 shader alongside the original for A/B tests. The blocked shader validated on retail Series X at 714.570 GFLOP/s versus 424.485 for baseline, both max error 0. The v0.7.0 persistent session validated all 24 jobs, but was slower than Mac alone (0.7244x). v0.8.0 compact Monte Carlo validated 8/8 counts twice on retail Series X; single 50/50 trial 0.8537x, single 25/75 trial 2.0184x (48.187 ms local vs 23.874 ms hybrid), repeatability not established. v0.9.0 validated persistent Monte Carlo sessions and calibrated split selection on retail Xbox Series X: median 2.6808x warm speedup, 144/144 aggregate counts validated in one session (7 measured warm trials, 14 Mac trials). v0.10.0 grouped Monte Carlo validated 576/576 counts and measured 3.4933x warm speedup in one session (7 warm hybrid trials). v0.11.0 validated a trained 64→64→10 MLP on retail Series X (344/360 held-out correct; 5,760 repeated images: local 0.754 ms, all-Xbox 24.946 ms, hybrid 20.445 ms; GPU-only 2.825 ms; all logits and predictions validated). v0.12.0 validates 301,066-parameter MLP on retail Xbox; held-out 356/360, full logits matched (max error 0 reported), 5,760 repeated images: local 7.024 ms, Xbox 55.035 ms, GPU 33.128 ms, hybrid 43.174 ms. v0.13.0 validated FP32 A/B (GPU 33.070 ms tiled vs 7.741 ms blocked, 4.2721x); compact 20% Xbox split measured 6.591 ms and 1.0451x speedup vs matched Mac classification baseline in one session, reproducibility pending. v0.14.0 validated the 1,126,410-parameter classifier on retail Xbox: INT8 vs matched reference max logit error 1.14441e-5, GPU kernel speedup 1.0198x, hybrid compact 30% Xbox warm median 13.969 ms and 1.4090x vs Mac classification; one resident-data session only. v0.15.0 adds bounded streaming input requests, exact compact pixel encoding, a reusable Python API, wider route calibration and a streaming benchmark. One retail Xbox session validated streaming full FP32 probe and compact predictions; 5,760 rows/request, Mac 20.065 ms, hybrid 17.956 ms (1.1174x warm), 20% Xbox; model setup 1.296 s excluded, reproducibility pending. v0.16.0 adds bounded FP32 Transformer GPU operator conformance (RMSNorm, RoPE, causal attention with explicit KV prefix, SwiGLU). No trained Transformer, persistent KV cache or LLM support. One retail Xbox Series X session passed 24/24 requests and 364,160 FP32 output values; largest absolute error 9.53674e-6 (RoPE). v0.16.1 adds saved private LAN pairing and optional remembered Mac bind for all bundled LAN helpers. No new GPU operators; saved pairing and 24/24 operator requests validated on retail Xbox. v0.17.0 adds a fixed synthetic resident decoder block with session-scoped KV cache (validated on retail Xbox: 9/9 requests, 16,640 FP32 outputs, max abs error 2.68221e-7). v0.18.0 adds up to eight distinct synthetic decoder blocks with 128-token per-layer session KV caches and one command list per request; retail GPU validation pending. [Stack guide](docs/TRANSFORMER-STACK.md). [Block guide](docs/TRANSFORMER-BLOCK.md). See [pairing guide](docs/PAIRING.md). See [Transformer guide](docs/TRANSFORMER-OPS.md). See [streaming guide](docs/STREAM-INFERENCE.md). See [inference guide](docs/DIGITS-INFERENCE.md). See [grouped benchmark](docs/MONTE-GROUP.md). See [session guide](docs/MONTE-SESSION.md). See [GPU optimization guide](docs/GPU-OPTIMIZATION.md).

## Start here

Italian step-by-step installation for a Mac user: [docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md).

The supported path is to push the entire directory (including the hidden `.github` folder) to a GitHub repository, run the **Build signed Xbox UWP APPX** workflow, and download the resulting artifact if the build succeeds. A GitHub-hosted Windows runner compiles the shaders and UWP app, creates a development certificate, signs the x64 APPX and stages dependencies. A separate Windows machine is not required for this workflow.

## Benchmarks

| Test | Method | Output |
|---|---|---|
| Memory budget | WinRT MemoryManager | app usage, limit and remaining MiB |
| Bounded allocation | touch pages, up to 64 MiB subject to budget | completed chunk and observed usage |
| CPU FP32 GEMM | 512² matrices; transposed B; 1, 2, 4, optionally 8 workers | median wall time, GFLOP/s, checksum |
| CPU copy | two buffers of up to 32 MiB each, budget bound | effective read+write GB/s |
| Direct3D 11 | hardware device creation at FL 11.0 | HRESULT |
| Direct3D 12 | device at FL 11.0, adapter query and optional capability checks | device, adapter, SM6.0 and native 16-bit ops probes |
| GPU FP32 GEMM | tiled 16×16 HLSL shader, 256², 512² and 1024² matrices | median submit+wait and optional GPU timestamp bandwidth-independent compute rate |
| GPU vector addition | 1,048,576 floats; 256 threads/group | effective read+write GB/s, wall and optional GPU timestamp |
| Correctness | full GPU readback vs deterministic CPU result | PASS/FAIL; failed kernels do not publish throughput |

CPU timings include matrix transpose, allocation and thread creation; GPU dispatch timings exclude initial upload, buffer allocation and final validation. GPU and CPU metrics are **not directly end-to-end comparable**. See [docs/METODO.md](docs/METODO.md).

## Repository layout

- `App.xaml*`: native UWP XAML UI and background work, report saved to LocalState.
- `src/core.*`: portable CPU, memory and validation code.
- `src/gpu.*`: D3D11 probe and D3D12 compute, root descriptors, default/upload/readback buffers, synchronization and GPU timestamp queries.
- `shaders/`: HLSL cs_5_1 compute kernels.
- `ConsoleGrid.vcxproj`, `Package.appxmanifest`, `Assets/`: UWP project and resources.
- `scripts/build.ps1`: Windows build, signing and package validation.
- `.github/workflows/build.yml`: portable tests and Windows APPX artifact.
- `tests/core_test.cpp`: portable deterministic tests.
- `docs/`: deployment, methodology and initial validation status.

## Local portable test (Mac/Linux)

Requires a C++14 compiler. On macOS, if needed install the Apple command line tools with `xcode-select --install`.

```sh
c++ -std=c++14 -O3 -Wall -Wextra -pthread -Isrc src/core.cpp tests/core_test.cpp -o core_test
./core_test
```

This tests the portable core on the computer running the command, not the Xbox GPU.

## Windows build

Visual Studio 2022 with the C++ Universal Windows Platform v143 workload, Windows SDK 10.0.22621.0, PowerShell and Windows SDK FXC / MakeAppx / SignTool.

```powershell
powershell -NoProfile -File scripts/build.ps1
```

The CI invokes `scripts/build.ps1 -VerifyOnCI` in an isolated runner, checking the signature there. A fresh certificate is created for each build. Only its public CER is exported; do not treat it as a long-term release signing identity.

## Limitations and resources

Microsoft's Xbox UWP documentation specifies x64, foreground budgets of 1 GB for apps and 5 GB for Creators Program games, shared hardware access and Direct3D 11/12 feature level 11.0 on Series X|S. It is not a guarantee of actual budget or GPU performance for an individual retail Dev Mode package. This application uses normal UWP app classification, not a game classification workaround. Reported memory limits are values measured through OS APIs, not a physical RAM inventory. We do not assume access to all 16 GB, native FP16, DirectML, custom GDK resources, or theoretical console TFLOPS.

Official references:
- [Xbox UWP system resource allocation](https://learn.microsoft.com/en-us/previous-versions/windows/uwp/xbox-apps/system-resource-allocation)
- [Xbox UWP build and sideload options](https://learn.microsoft.com/en-us/windows/uwp/apps-for-xbox/development-options)
- [Microsoft UWP automated packaging](https://learn.microsoft.com/en-us/windows/uwp/packaging/auto-build-package-uwp-apps)
- [Windows Device Portal overview](https://learn.microsoft.com/en-us/windows/uwp/debug-test-perf/device-portal)
- [Microsoft development signing certificate](https://learn.microsoft.com/windows/msix/package/create-certificate-package-signing)
- [D3D12 root signature overview](https://learn.microsoft.com/en-us/windows/win32/direct3d12/root-signatures-overview)
- [GitHub Windows runner image](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md)

Microsoft SDKs, the Microsoft runtime dependency and GitHub infrastructure are not part of this MIT license; use them under their respective terms.


## v0.20.0 — external pretrained Stories260K

Experimental specialized decoder for karpathy/tinyllamas Stories260K (FP32,
five blocks, 8 query / 4 KV heads, adjacent-pair RoPE). The Mac helper downloads
and verifies the upstream model and tokenizer, and validates every GPU hidden
state, logit and generated token. See [STORIES260K](docs/STORIES260K.md).
No arbitrary model import, Qwen or physical performance claim yet.
