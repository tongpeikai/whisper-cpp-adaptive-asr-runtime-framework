#include "whisper-runtime.h"
#include <cassert>
#include <chrono>
#include <thread>
using namespace whisper_runtime;
int main() {
    adaptive_scheduler s; assert(s.update(2.0, 0) == decode_mode::greedy);
    audio_ring_buffer b(4); assert(b.push({{1, 2, 3}, 0})); assert(!b.push({{4, 5}, 3})); assert(b.dropped_samples() == 2);
    endpoint_controller e(0, 100, 100, 1000); e.update(true, 0); e.update(false, 150); assert(e.ended()); assert(e.endpoint_latency_ms() == 150);
    context_manager c(3, .5f, 2); c.observe({1, 2}, .9f); c.observe({3, 4}, .1f); c.observe({5}, .1f); assert(c.isolated() && c.prompt().empty());
    transcript_stabilizer z(2); z.update("a"); z.update("ab"); z.update("ab"); assert(z.committed() == "ab");
    deadline_guard d(std::chrono::milliseconds(1)); std::this_thread::sleep_for(std::chrono::milliseconds(3)); assert(d.expired()); d.request_cancel(); assert(d.reason() == cancel_reason::requested);
    performance_attribution p(2); p.record({1,2,3,4,5}); p.record({1,2,5,4,3}); assert(p.peak_buffer() == 5 && p.percentile_inference(.5) >= 3);
    return 0;
}
