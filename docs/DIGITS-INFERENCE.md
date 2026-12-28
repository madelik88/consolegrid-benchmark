# ConsoleGrid 0.12.0: trained digits inference preview

Model: 64 normalized pixels -> 512 dense ReLU -> 512 dense ReLU -> 10 raw logits. 301,066
trained FP32 parameters. No softmax needed for classification (argmax).
Actual trained model, not repeated synthetic GEMM. Stratified split of
sklearn load_digits (1,437 train, 360 held-out, split seed 42). Training
uses sklearn 1.8.0 MLPClassifier, Adam, random state 42. The held-out
FP32 NumPy reference classified 356/360 correctly (98.89%) in the development training run; CI retrains and checks the actual packaged model (results may vary slightly). This is a
small image benchmark, not an LLM or generalization to arbitrary photos.

Dataset credit: E. Alpaydin and C. Kaynak (1998), Optical Recognition of
Handwritten Digits, UCI Machine Learning Repository,
https://doi.org/10.24432/C50P49, CC BY 4.0
(https://creativecommons.org/licenses/by/4.0/).
Data is the 1,797-image subset distributed by sklearn load_digits:
https://scikit-learn.org/stable/modules/generated/sklearn.datasets.load_digits.html
Bundled test pixels/labels are a stratified subset of that data; input
pixels are normalized /16, and weights trained on the disjoint remainder.
Dataset derivatives retain CC BY 4.0; project source remains MIT.

On Mac in the extracted ZIP:
```bash
python3 -c "import numpy; print(numpy.__version__)"
python3 digits_inference.py --bind 192.168.0.79 --copies 1 --remote-percent 75 --trials 7
```
If numpy is unavailable, install it in your Python environment first.
Select **Run digits AI inference** and enter the generated code.
To test throughput with repeated images, use --copies 8 (2,880 images
per trial but 360 unique held-out images); repeated images are not extra
accuracy samples. Test distinct sessions and try 25%, 50%, 75% remote.
Accuracy, full-logit validation (atol=0.001, rtol=0.0001, exact argmax),
remote setup, local, all-Xbox and hybrid times are reported. Three tiled rectangular GEMM shaders with fused bias and ReLU keep both hidden activations on GPU. Preload data
and weights once into GPU memory, then request image ranges; every
request returns all logits. Local baseline uses NumPy FP32 matmul.
Both modes include output allocation and concurrent dispatch overhead;
warm timings exclude setup and verification, but include network traffic.
Application bytes reported explicitly. Cold-start and GPU timestamp
reported separately. Tests use actual trained model and a simulated peer;
real HLSL accuracy and throughput require console testing.

Protocol CGI2 + pairing; uint32 rows (1..8192), rounds (1..32), 301066 FP32
weights, rows*64 FP32 pixels; IRD1 + uint64 setup microseconds;
per request uint32 first,n, INF1 + first,n + three uint64 timings,
n*10 FP32 logits, PASS or FAIL. Little endian. Unencrypted trusted LAN
only, 60s socket watchdog, 15s GPU fence. No arbitrary foreign shaders.
Training can be reproduced with train_digits.py and NumPy/scikit-learn.

CI trains the model on Ubuntu, tests it, and transfers the same JSON to the Windows packaging job. For manual builds, run the training script first. The CGI2 protocol is intentionally incompatible with the v0.11.0 CGI1 helper. The model is a classifier, not an LLM; this version does not yet expose a general inference API.
