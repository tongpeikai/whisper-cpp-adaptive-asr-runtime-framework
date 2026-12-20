#include "common.h"
#include "common-whisper.h"
#include "whisper.h"
#include "whisper-runtime.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

int main(int argc, char ** argv) {
    if (argc < 3) {
        fprintf(stderr, "usage: %s model.wav-or-model audio.wav [chunk_ms]\n", argv[0]);
        return 1;
    }
    const std::string model = argv[1];
    const std::string audio = argv[2];
    const int chunk_ms = argc > 3 ? std::max(100, atoi(argv[3])) : 1000;

    std::vector<float> pcm;
    std::vector<std::vector<float>> stereo;
    if (!read_audio_data(audio.c_str(), pcm, stereo, false)) return 2;
    whisper_context_params cp = whisper_context_default_params();
    whisper_context * ctx = whisper_init_from_file_with_params(model.c_str(), cp);
    if (!ctx) return 3;

    whisper_runtime::audio_ring_buffer buffer(static_cast<size_t>(WHISPER_SAMPLE_RATE * 4));
    whisper_runtime::endpoint_controller endpoint(100, 300, 250, 30000);
    whisper_runtime::transcript_stabilizer stabilizer(2);
    whisper_runtime::performance_attribution metrics;
    const size_t chunk = static_cast<size_t>(WHISPER_SAMPLE_RATE * chunk_ms / 1000);
    size_t offset = 0;
    while (offset < pcm.size()) {
        const size_t n = std::min(chunk, pcm.size() - offset);
        whisper_runtime::audio_block block;
        block.timestamp_ms = static_cast<int64_t>(offset * 1000 / WHISPER_SAMPLE_RATE);
        block.samples.assign(pcm.begin() + offset, pcm.begin() + offset + n);
        for (size_t sub = 0; sub < n; sub += WHISPER_SAMPLE_RATE / 10) {
            const size_t sub_n = std::min(static_cast<size_t>(WHISPER_SAMPLE_RATE / 10), n - sub);
            double energy = 0.0;
            for (size_t j = 0; j < sub_n; ++j) energy += block.samples[sub + j] * block.samples[sub + j];
            endpoint.update(energy / sub_n > 0.0001, block.timestamp_ms + static_cast<int64_t>(sub * 1000 / WHISPER_SAMPLE_RATE));
        }
        if (!buffer.push(std::move(block))) {
            fprintf(stderr, "replay: buffer overflow at %zu ms\n", offset * 1000 / WHISPER_SAMPLE_RATE);
            whisper_free(ctx);
            return 4;
        }

        whisper_runtime::audio_block input;
        buffer.pop(input);
        const auto begin = std::chrono::steady_clock::now();
        whisper_full_params wp = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        wp.print_progress = false;
        wp.print_realtime = false;
        wp.print_timestamps = false;
        wp.no_timestamps = true;
        wp.language = "en";
        wp.n_threads = 2;
        if (whisper_full(ctx, wp, input.samples.data(), input.samples.size()) != 0) {
            whisper_free(ctx);
            return 5;
        }
        std::string tentative;
        for (int i = 0; i < whisper_full_n_segments(ctx); ++i) tentative += whisper_full_get_segment_text(ctx, i);
        const std::string committed = stabilizer.update(tentative);
        const double elapsed = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count();
        metrics.record({ 0.0, 0.0, elapsed, 0.0, buffer.size() });
        fprintf(stdout, "window_ms=%lld tentative=%s committed=%s revisions=%zu\n",
                static_cast<long long>(input.timestamp_ms), tentative.c_str(), committed.c_str(), stabilizer.revisions());
        std::this_thread::sleep_for(std::chrono::milliseconds(chunk_ms));
        offset += n;
    }
    fprintf(stderr, "replay: windows=%zu peak_buffer=%zu p95_inference_ms=%.2f endpoint_latency_ms=%lld unexpected_cuts=%d final=%s\n",
            (pcm.size() + chunk - 1) / chunk, buffer.peak(), metrics.percentile_inference(.95),
            static_cast<long long>(endpoint.endpoint_latency_ms()), endpoint.unexpected_cuts(), stabilizer.flush().c_str());
    whisper_free(ctx);
    return 0;
}
