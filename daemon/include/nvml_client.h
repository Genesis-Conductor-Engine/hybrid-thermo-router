#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace thermokernel {

struct GpuSample {
    int index{};
    std::string name;
    int temperature_c{};
    int fan_speed_pct{};
    int power_draw_w{};
    int power_limit_w{};
    int gpu_utilization_pct{};
    int memory_utilization_pct{};
    int memory_used_mb{};
    int memory_total_mb{};
    int sm_clock_mhz{};
    int mem_clock_mhz{};
    int fan_rpm{};
    bool fan_control_active{false};
    bool throttle_active{false};
    int current_power_limit_w{};
    int current_clock_offset_mhz{};
    std::string workload_tag;  // e.g., "torx-cudaq" if detected
};

class NvmlClient {
   public:
    NvmlClient();
    ~NvmlClient();

    bool init();
    void shutdown();
    bool ok() const { return initialized_; }
    int device_count() const;
    std::vector<GpuSample> sample_all();
    bool set_fan_speed(int device_index, int pct);
    bool set_power_limit(int device_index, int watts);
    bool set_clock_offset(int device_index, int offset_mhz);

   private:
    bool initialized_{false};
    void* devices_[16]{};  // nvmlDevice_t handles, up to 16 GPUs
    int count_{0};
};

}  // namespace thermokernel
