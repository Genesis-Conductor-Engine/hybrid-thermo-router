#pragma once

#include "config.h"
#include "nvml_client.h"

#include <vector>

namespace thermokernel {

class ThermalController {
   public:
    explicit ThermalController(NvmlClient* nvml, const DaemonConfig& cfg);

    // Sample all GPUs, apply fan and throttle policy, return current state.
    std::vector<GpuSample> tick();

    // Re-evaluate a single GPU against configured rules.
    void apply_policy(GpuSample& sample, const GpuConfig* cfg);

   private:
    int interpolate_fan(int temp, const std::vector<FanCurvePoint>& curve);
    NvmlClient* nvml_;
    DaemonConfig cfg_;
};

}  // namespace thermokernel
