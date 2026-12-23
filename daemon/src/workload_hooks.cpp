#include "workload_hooks.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace thermokernel {

WorkloadHintFn WorkloadHooks::cudaq_heuristic() {
    return [](GpuSample& s) {
        // CUDA-Q classical/quantum hybrid simulations tend to keep SM clocks
        // high and use moderate memory. If the GPU is busy and hot, tag it.
        if (s.gpu_utilization_pct > 30 && s.sm_clock_mhz > 1000 && s.temperature_c > 60) {
            if (s.workload_tag.empty()) s.workload_tag = "cudaq";
        }
    };
}

#ifdef __linux__
static bool process_exists(const std::string& needle) {
    std::ifstream cmdline("/proc/self/cmdline");
    std::string self((std::istreambuf_iterator<char>(cmdline)),
                     std::istreambuf_iterator<char>());
    // A real implementation would iterate /proc/[pid]/cmdline and comm.
    // This stub checks only the daemon's own command line for demonstration.
    return self.find(needle) != std::string::npos;
}
#else
static bool process_exists(const std::string&) { return false; }
#endif

WorkloadHintFn WorkloadHooks::torx_heuristic() {
    return [](GpuSample& s) {
        // Stub: detect a Torx.ai process. In production, scan /proc for
        // executables or container names containing "torx".
        if (process_exists("torx") || process_exists("torx.ai")) {
            s.workload_tag = "torx";
        }
    };
}

void WorkloadHooks::apply_all(GpuSample& sample, const std::vector<WorkloadHintFn>& hooks) {
    for (const auto& hook : hooks) hook(sample);
}

}  // namespace thermokernel
