#include "../include/whisper-runtime.h"
#include <algorithm>
#include <sstream>

namespace whisper_runtime {
adaptive_scheduler::adaptive_scheduler(scheduler_config c) : config_(c) {}
decode_mode adaptive_scheduler::update(double rtf, double backlog) {
    ewma_ = ewma_ == 0 ? rtf : 0.8 * ewma_ + 0.2 * rtf;
    if (cooldown_left_ > 0) --cooldown_left_;
    if (cooldown_left_ == 0 && (ewma_ > config_.target_rtf * 1.1 || backlog > 2.0)) { mode_ = decode_mode::greedy; cooldown_left_ = config_.cooldown; }
    else if (cooldown_left_ == 0 && ewma_ < config_.target_rtf * 0.8 && backlog < 0.5) { mode_ = decode_mode::beam; cooldown_left_ = config_.cooldown; }
    return mode_;
}

audio_ring_buffer::audio_ring_buffer(size_t c) : capacity_samples_(c) {}
bool audio_ring_buffer::push(audio_block block) {
    if (block.samples.size() > capacity_samples_ - samples_) { dropped_samples_ += block.samples.size(); return false; }
    samples_ += block.samples.size(); peak_samples_ = std::max(peak_samples_, samples_); queue_.push_back(std::move(block)); return true;
}
bool audio_ring_buffer::pop(audio_block & block) { if (queue_.empty()) return false; block = std::move(queue_.front()); queue_.pop_front(); samples_ -= block.samples.size(); return true; }

endpoint_controller::endpoint_controller(int s, int e, int m, int x) : start_ms_(s), end_ms_(e), min_speech_ms_(m), max_segment_ms_(x) {}
void endpoint_controller::update(bool speech, int64_t t) {
    if (ended_) return;
    if (speech) {
        if (candidate_start_ < 0) candidate_start_ = t;
        if (speech_start_ < 0 && t - candidate_start_ >= start_ms_) speech_start_ = candidate_start_;
        if (speech_start_ >= 0) last_speech_ = t;
    } else if (speech_start_ < 0) {
        candidate_start_ = -1;
    }
    if (speech_start_ >= 0 && t - speech_start_ >= max_segment_ms_) { ++unexpected_cuts_; ended_ = true; return; }
    if (speech_start_ >= 0 && last_speech_ >= 0 && t - last_speech_ >= end_ms_ && t - speech_start_ >= min_speech_ms_) { endpoint_latency_ms_ = t - last_speech_; ended_ = true; }
}
void endpoint_controller::reset() { candidate_start_ = speech_start_ = last_speech_ = -1; endpoint_latency_ms_ = 0; ended_ = false; }

context_manager::context_manager(size_t n, float c, int a) : max_tokens_(n), min_confidence_(c), anomaly_limit_(a) {}
void context_manager::observe(const std::vector<int32_t> & tokens, float confidence) {
    if (confidence < min_confidence_) { if (++anomalies_ >= anomaly_limit_) { prompt_.clear(); isolated_ = true; } return; }
    anomalies_ = 0; isolated_ = false; prompt_.insert(prompt_.end(), tokens.begin(), tokens.end());
    if (prompt_.size() > max_tokens_) prompt_.erase(prompt_.begin(), prompt_.begin() + (prompt_.size() - max_tokens_));
}
void context_manager::reset() { prompt_.clear(); anomalies_ = 0; isolated_ = false; }

transcript_stabilizer::transcript_stabilizer(size_t n) : required_(n) {}
std::string transcript_stabilizer::update(const std::string & text) {
    if (text == candidate_) ++consistent_; else { candidate_ = text; consistent_ = 1; ++revisions_; }
    if (consistent_ >= required_) committed_ = candidate_; return candidate_;
}
std::string transcript_stabilizer::flush() { committed_ = candidate_; return committed_; }

deadline_guard::deadline_guard(std::chrono::steady_clock::duration t) : deadline_(std::chrono::steady_clock::now() + t) {}
bool deadline_guard::expired() const { return std::chrono::steady_clock::now() >= deadline_; }
void deadline_guard::request_cancel() { cancelled_ = true; }
cancel_reason deadline_guard::reason() const { return cancelled_ ? cancel_reason::requested : (expired() ? cancel_reason::deadline : cancel_reason::none); }

performance_attribution::performance_attribution(size_t n) : max_samples_(n) {}
void performance_attribution::record(phase_sample s) { peak_buffer_ = std::max(peak_buffer_, s.buffered); if (samples_.size() == max_samples_) samples_.pop_front(); samples_.push_back(s); }
double performance_attribution::percentile_inference(double p) const { if (samples_.empty()) return 0; std::vector<double> v; for (const auto & s : samples_) v.push_back(s.inference_ms); std::sort(v.begin(), v.end()); size_t i = std::min(v.size() - 1, static_cast<size_t>(p * v.size())); return v[i]; }
std::string performance_attribution::csv() const { std::ostringstream o; o << "wait_ms,endpoint_ms,inference_ms,merge_ms,buffered\n"; for (const auto & s : samples_) o << s.wait_ms << ',' << s.endpoint_ms << ',' << s.inference_ms << ',' << s.merge_ms << ',' << s.buffered << '\n'; return o.str(); }
}
