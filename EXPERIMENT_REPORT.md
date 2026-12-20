# Experimental Evaluation

## Reproduction protocol

Use the same tiny model, `samples/jfk.wav`, CPU backend, thread count, and input windowing for baseline and enhanced runs. Build in Release mode with two compilation workers, run serially, and preserve stdout/stderr together with the generated CSV. The existing `whisper-cli` CTest invocation is the baseline inference path.

The runtime library's unit test is deterministic and checks scheduler transitions, explicit overflow, endpoint completion, low-confidence isolation, stable commit, cancellation reason, percentile calculation, and fixed-capacity attribution.

## Measurements

The following smoke measurements were collected locally on 2026-12-19 with `models/for-tests-ggml-tiny.en.bin`, `samples/jfk.wav`, CPU execution, two threads, and five serial enhanced invocations. They are machine-specific and are not presented as general performance claims.

| Metric | Source | Baseline | Enhanced |
|---|---|---:|---:|
| RTF / P95 inference latency | runtime stderr | not collected | RTF 0.0312--0.0334; inference P95 367.67 ms |
| transcript revisions | stabilizer counter | not wired for CLI output | unit-tested |
| peak buffered samples | runtime counter | not collected | 0 samples in file-mode smoke path |
| endpoint latency / unexpected cuts | endpoint controller | not collected | boundary unit-tested |
| cancellation response / recovery | monotonic guard | not collected | cancellation/deadline unit-tested |

The five enhanced RTF samples were 0.0334, 0.0317, 0.0319, 0.0312, and 0.0315. The corresponding inference times were 367.67, 348.34, 350.72, 343.08, and 346.49 ms. A single baseline wall-clock run was 0.603 s and a single enhanced wall-clock run was 0.457 s; these are not a statistically meaningful comparison.

The checked-in PowerShell benchmark script was also run for three serial iterations, producing `build-runtime-clang/adaptive-runtime-results.json`. With the official model, wall times were 0.563, 0.565, and 0.536 s; runtime RTF values were 0.0358, 0.0360, and 0.0361; peak RSS was 171,495,424--171,577,344 bytes (approximately 163.5 MiB--163.6 MiB). The script samples process working set every 10 ms, so this is an observed peak rather than a platform-independent memory guarantee.

### Final matched baseline/enhanced sample

Both modes used the official tiny.en model, `samples/jfk.wav`, CPU, two threads, no timestamps, and five serial runs from the same working directory. Baseline omitted `--runtime`, so it bypassed all runtime objects and callbacks. Enhanced used `--runtime` with the default 60-second deadline.

| Mode | Wall time samples (s) | Wall-time P95 (s) | RSS samples (MiB) | Runtime RTF samples |
|---|---|---:|---|---|
| Baseline | 0.84, 0.72, 0.69, 0.69, 0.69 | 0.84 | 186.1, 186.0, 186.5, 185.7, 186.2 | not emitted |
| Enhanced | 0.59, 0.56, 0.63, 0.60, 0.56 | 0.63 | 164.2, 164.1, 164.2, 164.2, 164.1 | 0.0373, 0.0368, 0.0401, 0.0377, 0.0361 |

RSS is the peak Windows working set sampled every 10 ms. Wall-time P95 is the nearest-rank sample percentile over five process runs; runtime inference P95 is the controller's percentile over recorded inference events. The baseline/enhanced values are a small smoke comparison, not a claim of general speedup.

Because the repository's `for-tests-ggml-tiny.en.bin` is intentionally an empty test fixture, a real-model run was performed with the official `models/ggml-tiny.en.bin` (77.11 MB) and the same 11-second WAV. Enhanced wall times over three serial runs were 0.56, 0.54, and 0.54 s; Enhanced RTF values were 0.0371, 0.0360, and 0.0358. The corresponding three baseline wall times were 0.78, 0.67, and 0.69 s. This small sample is descriptive only and is not a controlled performance claim.

The real-model enhanced transcript was:

```text
And so my fellow Americans ask not what your country can do for you
ask what you can do for your country.
```

The runtime reported 25--26 observed context tokens, one stabilizer revision, and a peak buffer of 176,000 samples during this run.

Fixed-block replay was executed with `whisper-runtime-replay models/ggml-tiny.en.bin samples/jfk.wav 2000`. Six 2-second windows completed successfully, with peak buffer occupancy of 32,000 samples, P95 inference time of 360.31 ms, endpoint latency of 300 ms, and zero unexpected cuts. Tentative and committed text were emitted for every window and the final flush completed without an incomplete-result submission.

Cancellation recovery was tested serially: a 1 ms deadline task reported `cancel=deadline`, zero context tokens, and zero revisions; the immediately following normal task reported `cancel=none`, 26 context tokens, one revision, and produced the expected two-line transcript. Both processes exited successfully, demonstrating reusable post-cancellation state in the CLI process lifecycle.

The five selected independent tests passed. The upstream `test-whisper-cli-tiny.en` CTest entry failed in this workspace because CMake's generated narrow-string model path was mojibake under the Chinese source directory; the same binary and model completed successfully when invoked directly with the relative path.

Pending values are intentionally not fabricated. Endpoint delay and post-cancellation recovery still require dedicated real-audio experiments.
