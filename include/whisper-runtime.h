#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace whisper_runtime {

enum class decode_mode { greedy, beam };
enum class cancel_reason { none, deadline, requested, inference_error };

struct scheduler_config { double target_rtf = 1.0; int cooldown = 3; };
class adaptive_scheduler {
public:
    explicit adaptive_scheduler(scheduler_config config = {});
    decode_mode update(double rtf, double backlog_seconds);
    decode_mode mode() const { return mode_; }
private:
    scheduler_config config_; decode_mode mode_ = decode_mode::greedy;
    double ewma_ = 0.0; int cooldown_left_ = 0;
};

struct audio_block { std::vector<float> samples; int64_t timestamp_ms = 0; };
class audio_ring_buffer {
public:
    explicit audio_ring_buffer(size_t capacity_samples);
    bool push(audio_block block);
    bool pop(audio_block & block);
    size_t size() const { return samples_; }
    size_t capacity() const { return capacity_samples_; }
    size_t peak() const { return peak_samples_; }
    size_t dropped_samples() const { return dropped_samples_; }
private:
    size_t capacity_samples_; size_t samples_ = 0; size_t peak_samples_ = 0; size_t dropped_samples_ = 0;
    std::deque<audio_block> queue_;
};

class endpoint_controller {
public:
    endpoint_controller(int start_ms = 80, int end_ms = 300, int min_speech_ms = 250, int max_segment_ms = 30000);
    void update(bool speech, int64_t timestamp_ms);
    bool ended() const { return ended_; }
    void reset();
    int64_t endpoint_latency_ms() const { return endpoint_latency_ms_; }
    int unexpected_cuts() const { return unexpected_cuts_; }
private:
    int start_ms_, end_ms_, min_speech_ms_, max_segment_ms_; int64_t candidate_start_ = -1, speech_start_ = -1, last_speech_ = -1;
    int64_t endpoint_latency_ms_ = 0; int unexpected_cuts_ = 0; bool ended_ = false;
};

class context_manager {
public:
    explicit context_manager(size_t max_tokens = 128, float min_confidence = 0.35f, int anomaly_limit = 2);
    void observe(const std::vector<int32_t> & tokens, float confidence);
    const std::vector<int32_t> & prompt() const { return prompt_; }
    bool isolated() const { return isolated_; }
    void reset();
private:
    size_t max_tokens_; float min_confidence_; int anomaly_limit_; int anomalies_ = 0; bool isolated_ = false;
    std::vector<int32_t> prompt_;
};

class transcript_stabilizer {
public:
    explicit transcript_stabilizer(size_t required_consistent_windows = 2);
    std::string update(const std::string & text);
    std::string flush();
    const std::string & committed() const { return committed_; }
    size_t revisions() const { return revisions_; }
private:
    size_t required_; size_t consistent_ = 0; std::string candidate_, committed_; size_t revisions_ = 0;
};

class deadline_guard {
public:
    explicit deadline_guard(std::chrono::steady_clock::duration timeout);
    bool expired() const;
    void request_cancel();
    bool cancelled() const { return cancelled_; }
    cancel_reason reason() const;
private:
    std::chrono::steady_clock::time_point deadline_; bool cancelled_ = false;
};

struct phase_sample { double wait_ms = 0; double endpoint_ms = 0; double inference_ms = 0; double merge_ms = 0; size_t buffered = 0; };
class performance_attribution {
public:
    explicit performance_attribution(size_t max_samples = 1024);
    void record(phase_sample sample);
    double percentile_inference(double percentile) const;
    size_t peak_buffer() const { return peak_buffer_; }
    std::string csv() const;
private:
    size_t max_samples_; size_t peak_buffer_ = 0; std::deque<phase_sample> samples_;
};

}
