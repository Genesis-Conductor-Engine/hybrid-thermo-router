#include "metrics.h"

#include <sstream>

namespace thermokernel {

std::string PrometheusExporter::render(const std::vector<GpuSample>& samples) {
    std::ostringstream out;
    out << "# HELP gpu_temperature_celsius GPU temperature in Celsius\n"
        << "# TYPE gpu_temperature_celsius gauge\n";
    for (const auto& s : samples) {
        out << "gpu_temperature_celsius{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.temperature_c << "\n";
    }
    out << "# HELP gpu_fan_speed_percent GPU fan speed percent\n"
        << "# TYPE gpu_fan_speed_percent gauge\n";
    for (const auto& s : samples) {
        out << "gpu_fan_speed_percent{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.fan_speed_pct << "\n";
    }
    out << "# HELP gpu_power_draw_watts GPU power draw in watts\n"
        << "# TYPE gpu_power_draw_watts gauge\n";
    for (const auto& s : samples) {
        out << "gpu_power_draw_watts{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.power_draw_w << "\n";
    }
    out << "# HELP gpu_power_limit_watts GPU power limit in watts\n"
        << "# TYPE gpu_power_limit_watts gauge\n";
    for (const auto& s : samples) {
        out << "gpu_power_limit_watts{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.current_power_limit_w << "\n";
    }
    out << "# HELP gpu_utilization_percent GPU utilization percent\n"
        << "# TYPE gpu_utilization_percent gauge\n";
    for (const auto& s : samples) {
        out << "gpu_utilization_percent{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.gpu_utilization_pct << "\n";
    }
    out << "# HELP gpu_memory_used_mb GPU memory used in MB\n"
        << "# TYPE gpu_memory_used_mb gauge\n";
    for (const auto& s : samples) {
        out << "gpu_memory_used_mb{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << s.memory_used_mb << "\n";
    }
    out << "# HELP gpu_throttle_active GPU throttling active\n"
        << "# TYPE gpu_throttle_active gauge\n";
    for (const auto& s : samples) {
        out << "gpu_throttle_active{gpu=\"" << s.index << "\",name=\"" << s.name << "\"} "
            << (s.throttle_active ? 1 : 0) << "\n";
    }
    return out.str();
}

static std::string json_escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default: out += c;
        }
    }
    return out;
}

std::string gpu_samples_to_json(const std::vector<GpuSample>& samples) {
    std::ostringstream out;
    out << "{\"gpus\":[";
    for (size_t i = 0; i < samples.size(); ++i) {
        const auto& s = samples[i];
        out << "{"
            << "\"index\":" << s.index << ","
            << "\"name\":\"" << json_escape(s.name) << "\","
            << "\"temperature_c\":" << s.temperature_c << ","
            << "\"fan_speed_pct\":" << s.fan_speed_pct << ","
            << "\"fan_rpm\":" << s.fan_rpm << ","
            << "\"fan_control_active\":" << (s.fan_control_active ? "true" : "false") << ","
            << "\"power_draw_w\":" << s.power_draw_w << ","
            << "\"power_limit_w\":" << s.power_limit_w << ","
            << "\"current_power_limit_w\":" << s.current_power_limit_w << ","
            << "\"gpu_utilization_pct\":" << s.gpu_utilization_pct << ","
            << "\"memory_utilization_pct\":" << s.memory_utilization_pct << ","
            << "\"memory_used_mb\":" << s.memory_used_mb << ","
            << "\"memory_total_mb\":" << s.memory_total_mb << ","
            << "\"sm_clock_mhz\":" << s.sm_clock_mhz << ","
            << "\"mem_clock_mhz\":" << s.mem_clock_mhz << ","
            << "\"current_clock_offset_mhz\":" << s.current_clock_offset_mhz << ","
            << "\"throttle_active\":" << (s.throttle_active ? "true" : "false") << ","
            << "\"workload_tag\":\"" << json_escape(s.workload_tag) << "\""
            << "}";
        if (i + 1 < samples.size()) out << ",";
    }
    out << "]}";
    return out.str();
}

}  // namespace thermokernel
