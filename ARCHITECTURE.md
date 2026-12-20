# Adaptive ASR Runtime Framework

The runtime is an additive C++11 library in `include/whisper-runtime.h` and `src/whisper-runtime.cpp`. It does not alter Whisper or GGML model evaluation. The library provides bounded, deterministic control state that an application can call around existing `whisper_full()` windows.

## Components

1. `adaptive_scheduler` tracks an EWMA of RTF and backlog, then selects existing greedy or beam configurations with hysteresis and cooldown.
2. `endpoint_controller` applies speech start/end hysteresis, minimum speech duration, and a maximum segment bound.
3. `audio_ring_buffer` has a hard sample capacity and rejects overflow while retaining block timestamps and counters.
4. `context_manager` bounds token history and clears it after repeated low-confidence observations. Confidence is an observed signal, not a calibrated probability.
5. `transcript_stabilizer` separates the tentative candidate from the committed stable prefix using consecutive-window agreement.
6. `deadline_guard` uses `steady_clock` and distinguishes a requested cancellation from a deadline expiration. Applications should pass its predicate to Whisper's abort callback.
7. `performance_attribution` retains a fixed-size phase-event buffer and exports CSV; percentile and peak-buffer queries are bounded.

The default Whisper APIs remain unchanged. Linking the library is optional for downstream users; the CLI target links it so a runtime controller can be enabled by a future/host integration without changing model code.

## Invariants

Overflow is explicit, timestamps are carried by `audio_block`, history is bounded, and monitoring storage is bounded. The runtime does not claim hard real-time guarantees or confidence calibration.
