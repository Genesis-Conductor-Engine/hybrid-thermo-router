#pragma once

#include <string>
#include <vector>

namespace thermokernel {

struct FanCurvePoint {
    int temp_c{};
    int fan_pct{};
};

struct ThrottleRule {
    int trigger_temp_c{};
    int target_power_limit_w{};  // 0 means do not change
    int target_clock_offset_mhz{};  // 0 means do not change
};

struct GpuConfig {
    int index{};
    std::string name;
    bool fan_control_enabled{false};
    bool throttle_enabled{false};
    std::vector<FanCurvePoint> fan_curve;
    std::vector<ThrottleRule> throttle_rules;
};

struct DaemonConfig {
    int http_port{9090};
    std::string http_bind{"127.0.0.1"};  // localhost-only by default for safety
    std::string metrics_path{"/metrics"};
    std::string api_path{"/api/status"};
    int poll_interval_ms{1000};
    std::vector<GpuConfig> gpus;
    std::string workload_plugin_path{};  // optional .so for Torx.ai / CUDA-Q hooks
};

DaemonConfig load_config(const std::string& path);
DaemonConfig default_config();

}  // namespace thermokernel
