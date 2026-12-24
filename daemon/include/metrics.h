#pragma once

#include "nvml_client.h"

#include <string>
#include <vector>

namespace thermokernel {

class PrometheusExporter {
   public:
    std::string render(const std::vector<GpuSample>& samples);
};

std::string gpu_samples_to_json(const std::vector<GpuSample>& samples);

}  // namespace thermokernel
