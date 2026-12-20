# Whisper.cpp Adaptive ASR Runtime Framework

## Abstract

This work adds a CPU-oriented runtime control library around the existing whisper.cpp inference API. It addresses scheduling, endpoint decisions, buffering, context propagation, transcript stability, cancellation, and phase attribution without training or modifying model weights.

## Build and test

Configure with an available CMake generator, enable `WHISPER_BUILD_TESTS`, build with at most two workers, and run the `test-whisper-runtime` CTest target. The repository's existing tiny-model tests remain the reference for end-to-end inference. No model weights or build outputs are included in this change.

For fixed-block WAV replay, build `whisper-runtime-replay` and run:

```text
whisper-runtime-replay models/ggml-tiny.en.bin samples/jfk.wav 2000
```

The final argument is the block size in milliseconds. Each block passes through the bounded buffer and existing Whisper API; the executable prints tentative/committed text, revisions, peak buffer occupancy, and P95 inference time.

## Experimental status

The unit tests validate boundary and state-transition semantics. RTF, P95 latency, endpoint delay, cancellation response, peak buffer occupancy, and RSS must be collected on the target machine with a fixed model/audio/thread configuration; this document intentionally reports no unmeasured numbers.

## Upstream attribution and license

Whisper inference, model formats, VAD, and timing APIs are provided by the upstream whisper.cpp project. This repository retains the upstream `LICENSE` and `AUTHORS` files.
