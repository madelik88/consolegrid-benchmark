#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ "$(uname -m)" == "arm64" ]]; then
    arch=(-mcpu=apple-m1)
else
    arch=()
fi
clang++ -O3 -std=c++14 -ffp-contract=off -pthread "${arch[@]}" src/tiny_llm.cpp src/tiny_llm_quant.cpp src/portable_kernels.cpp advanced_cli.cpp -o consolegrid-mac
echo "Ready: ./consolegrid-mac model.cgq tokenizer.bin"
