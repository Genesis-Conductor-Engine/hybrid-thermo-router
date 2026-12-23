#pragma once

#include "nvml_client.h"

#include <functional>
#include <string>
#include <vector>

namespace thermokernel {

// Workload hints are used to bias thermal decisions when the daemon is
// co-located with GPU workloads such as Torx.ai or NVIDIA CUDA-Q jobs.
// A hook receives the current sample and may set sample.workload_tag.
using WorkloadHintFn = std::function<void(GpuSample&)>;

class WorkloadHooks {
   public:
    // Register built-in heuristic: mark a GPU as "cudaq" when its compute
    // utilization is high and memory contains a known CUDA-Q process pattern.
    static WorkloadHintFn cudaq_heuristic();

    // Register built-in heuristic: mark a GPU as "torx" when a process named
    // torx or containing "torx" is present. This is a stub; on Linux the real
    // implementation would inspect /proc.
    static WorkloadHintFn torx_heuristic();

    // Apply all registered hints to a sample.
    static void apply_all(GpuSample& sample, const std::vector<WorkloadHintFn>& hooks);
};

}  // namespace thermokernel
