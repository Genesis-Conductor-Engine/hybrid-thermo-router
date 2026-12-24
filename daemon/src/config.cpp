#include "config.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace thermokernel {

static int parse_int(const std::string& s) {
    return std::stoi(s);
}

static std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static std::vector<FanCurvePoint> parse_fan_curve(const std::string& text) {
    std::vector<FanCurvePoint> curve;
    std::stringstream ss(text);
    std::string pair;
    while (std::getline(ss, pair, ',')) {
        auto colon = pair.find(':');
        if (colon == std::string::npos) continue;
        FanCurvePoint pt;
        pt.temp_c = parse_int(trim(pair.substr(0, colon)));
        pt.fan_pct = parse_int(trim(pair.substr(colon + 1)));
        curve.push_back(pt);
    }
    if (curve.empty()) {
        curve = {{40, 30}, {60, 50}, {75, 80}, {85, 100}};
    }
    return curve;
}

DaemonConfig default_config() {
    DaemonConfig cfg;
    cfg.http_port = 9090;
    cfg.poll_interval_ms = 1000;
    cfg.gpus.push_back({0, "gpu-0", true, true, {{40, 30}, {60, 50}, {75, 80}, {85, 100}}, {{85, 250, -150}, {95, 200, -300}}});
    return cfg;
}

DaemonConfig load_config(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        return default_config();
    }
    DaemonConfig cfg = default_config();
    std::string line;
    GpuConfig* current = nullptr;
    while (std::getline(f, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        if (line == "[daemon]") {
            current = nullptr;
            continue;
        }
        if (line.rfind("[gpu ", 0) == 0) {
            size_t end = line.find(']');
            int idx = parse_int(line.substr(5, end - 5));
            cfg.gpus.push_back({idx, "gpu-" + std::to_string(idx), true, true, {}, {}});
            current = &cfg.gpus.back();
            continue;
        }
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));
        if (current) {
            if (key == "fan_curve") current->fan_curve = parse_fan_curve(val);
            if (key == "fan_control_enabled") current->fan_control_enabled = (val == "true" || val == "1");
            if (key == "throttle_enabled") current->throttle_enabled = (val == "true" || val == "1");
        } else {
            if (key == "http_port") cfg.http_port = parse_int(val);
            if (key == "http_bind") cfg.http_bind = val.empty() ? "127.0.0.1" : val;
            if (key == "poll_interval_ms") cfg.poll_interval_ms = parse_int(val);
            if (key == "workload_plugin_path") cfg.workload_plugin_path = val;
        }
    }
    for (auto& gpu : cfg.gpus) {
        if (gpu.fan_curve.empty()) gpu.fan_curve = {{40, 30}, {60, 50}, {75, 80}, {85, 100}};
        if (gpu.throttle_rules.empty()) gpu.throttle_rules = {{85, 250, -150}, {95, 200, -300}};
    }
    return cfg;
}

}  // namespace thermokernel
