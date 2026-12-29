# ConsoleGrid — Xbox compute and inference research

ConsoleGrid is an MIT-licensed experimental native C++/CX, Direct3D and HLSL project for retail Xbox Series X in Developer Mode. It measures resource budgets, CPU/GPU compute and quantized language-model inference.

## Current experimental version: 0.32.0

The new [ConsoleGrid Advanced project](advanced/README.md) includes adaptive GPU residency, a bounded GGUF importer, a compact W4A8 Llama inference engine, and reproducible portable test fixtures. It is separate from the original benchmark below, whose build workflow remains unchanged.

**Measured on Xbox Series X:** TinyLlama 1.1B, 13.800 tokens/s using eight CPU workers; all 22 layers' linear projections also ran through GPU-resident buffers with exact validated logits, but were slower at 2.952 tokens/s. The experimental fused FFN failed the full-logit test, so no fused speedup is claimed. Attention and KV cache currently remain on CPU. [Read the benchmark results and limitations.](advanced/docs/BENCHMARK-v0.32.md)

- [Build and model preparation](advanced/README.md#build--run)
- [Italian instructions](advanced/LEGGIMI.txt)
- [Roadmap](advanced/README.md#limitations-and-roadmap)

No model weights or signed advanced APPX are included. This is an unofficial research project.

---

## Legacy ConsoleGrid Benchmark v0.1.0

A native C++/CX Universal Windows Platform (x64) experimental benchmarking application for retail Xbox Series X|S in Developer Mode. MIT licensed source. No GDK, jailbreak, remote execution service, networking capabilities or AI model needed.

**Status:** source prototype, not a certified Xbox binary. Portable C++ tests passed on Linux; the Windows build, self-signed package generation, shader compilation, installation and GPU execution have **not** yet been run. The GitHub Actions workflow is supplied to build and validate the APPX on Windows. Do not interpret the source release as an installable package.

## Start here

Italian step-by-step installation for a Mac user: [docs/INSTALLAZIONE.md](docs/INSTALLAZIONE.md).

The supported path is to push the entire directory (including the hidden `.github` folder) to a GitHub repository, run the **Build signed Xbox UWP APPX** workflow, and download the resulting artifact if the build succeeds. A GitHub-hosted Windows runner compiles the shaders and UWP app, creates a development certificate, signs the x64 APPX and stages dependencies. A separate Windows machine is not required for this workflow.

## Benchmarks

| Test | Method | Output |
|---|---|---|
| Memory budget | WinRT MemoryManager | app usage, limit and remaining MiB |
| Bounded allocation | touch pages, up to 64 MiB subject to budget | completed chunk and observed usage |
| CPU FP32 GEMM | 512² matrices; transposed B; 1, 2, 4 workers | median wall time, GFLOP/s, checksum |
| CPU copy | two buffers of up to 32 MiB each, budget bound | effective read+write GB/s |
| Direct3D 11 | hardware device creation at FL 11.0 | HRESULT |
| Direct3D 12 | device at FL 11.0, adapter query and optional capability checks | device, adapter, SM6.0 and native 16-bit ops probes |
| GPU FP32 GEMM | tiled 16×16 HLSL shader, 512² matrices | median submit+wait and optional GPU timestamp bandwidth-independent compute rate |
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
