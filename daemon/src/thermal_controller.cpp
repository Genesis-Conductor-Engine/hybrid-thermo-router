#include "thermal_controller.h"

#include <algorithm>
#include <cmath>

namespace thermokernel {

ThermalController::ThermalController(NvmlClient* nvml, const DaemonConfig& cfg) : nvml_(nvml), cfg_(cfg) {}

int ThermalController::interpolate_fan(int temp, const std::vector<FanCurvePoint>& curve) {
    if (curve.empty()) return 0;
    if (temp <= curve.front().temp_c) return curve.front().fan_pct;
    if (temp >= curve.back().temp_c) return curve.back().fan_pct;
    for (size_t i = 0; i + 1 < curve.size(); ++i) {
        const auto& a = curve[i];
        const auto& b = curve[i + 1];
        if (temp >= a.temp_c && temp <= b.temp_c) {
            if (b.temp_c == a.temp_c) return a.fan_pct;
            double t = static_cast<double>(temp - a.temp_c) / (b.temp_c - a.temp_c);
            return static_cast<int>(std::round(a.fan_pct + t * (b.fan_pct - a.fan_pct)));
        }
    }
    return curve.back().fan_pct;
}

void ThermalController::apply_policy(GpuSample& sample, const GpuConfig* cfg) {
    if (!cfg || !nvml_) return;

    // Fan curve policy
    if (cfg->fan_control_enabled) {
        int target = interpolate_fan(sample.temperature_c, cfg->fan_curve);
        if (nvml_->set_fan_speed(sample.index, target)) {
            sample.fan_speed_pct = target;
            sample.fan_control_active = true;
        }
    }

    // Throttle policy: pick the most aggressive rule whose trigger temp is met.
    if (cfg->throttle_enabled) {
        const ThrottleRule* active = nullptr;
        for (const auto& rule : cfg->throttle_rules) {
            if (sample.temperature_c >= rule.trigger_temp_c &&
                (!active || rule.trigger_temp_c >= active->trigger_temp_c)) {
                active = &rule;
            }
        }
        if (active) {
            bool changed = false;
            if (active->target_power_limit_w > 0 && active->target_power_limit_w != sample.current_power_limit_w) {
                if (nvml_->set_power_limit(sample.index, active->target_power_limit_w)) {
                    sample.current_power_limit_w = active->target_power_limit_w;
                    changed = true;
                }
            }
            if (active->target_clock_offset_mhz != 0 && active->target_clock_offset_mhz != sample.current_clock_offset_mhz) {
                if (nvml_->set_clock_offset(sample.index, active->target_clock_offset_mhz)) {
                    sample.current_clock_offset_mhz = active->target_clock_offset_mhz;
                    changed = true;
                }
            }
            sample.throttle_active = changed;
        }
    }
}

std::vector<GpuSample> ThermalController::tick() {
    auto samples = nvml_->sample_all();
    for (auto& s : samples) {
        const GpuConfig* gc = nullptr;
        for (const auto& c : cfg_.gpus) {
            if (c.index == s.index) {
                gc = &c;
                break;
            }
        }
        if (!gc && s.index < static_cast<int>(cfg_.gpus.size())) {
            gc = &cfg_.gpus[s.index];
        }
        apply_policy(s, gc);
    }
    return samples;
}

}  // namespace thermokernel
