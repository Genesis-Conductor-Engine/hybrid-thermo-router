#include "config.h"
#include "http_server.h"
#include "metrics.h"
#include "nvml_client.h"
#include "thermal_controller.h"
#include "workload_hooks.h"

#include <atomic>
#include <csignal>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

using namespace thermokernel;

static std::atomic<bool> g_running{true};
static std::mutex g_samples_mutex;
static std::vector<GpuSample> g_samples;
static DaemonConfig g_config;

static void signal_handler(int) { g_running = false; }

static std::pair<int, std::string> http_handler(const std::string& method,
                                                 const std::string& path,
                                                 const std::string& /*body*/) {
    if (method == "OPTIONS") {
        return {200, "{}"};
    }
    if (path == g_config.metrics_path) {
        PrometheusExporter exporter;
        std::lock_guard<std::mutex> lock(g_samples_mutex);
        return {200, exporter.render(g_samples)};
    }
    if (path == g_config.api_path) {
        std::lock_guard<std::mutex> lock(g_samples_mutex);
        return {200, gpu_samples_to_json(g_samples)};
    }
    if (path == "/api/config") {
        std::ostringstream out;
        out << "{\"http_port\":" << g_config.http_port
            << ",\"poll_interval_ms\":" << g_config.poll_interval_ms
            << ",\"gpus\":" << g_config.gpus.size()
            << ",\"workload_plugin_path\":\"" << g_config.workload_plugin_path << "\"}";
        return {200, out.str()};
    }
    return {404, "{\"error\":\"not found\"}"};
}

int main(int argc, char* argv[]) {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    std::string config_path = (argc > 1) ? argv[1] : "config/thermokernel.conf";
    g_config = load_config(config_path);

    NvmlClient nvml;
    if (!nvml.init()) {
        std::cerr << "Failed to initialize NVML. Is an NVIDIA driver loaded?\n";
        return 1;
    }

    int n = nvml.device_count();
    std::cout << "Thermokernel daemon started. Detected " << n << " NVIDIA GPU(s).\n";

    // Register workload hint hooks (Torx.ai / CUDA-Q stubs).
    std::vector<WorkloadHintFn> hooks;
    hooks.push_back(WorkloadHooks::cudaq_heuristic());
    hooks.push_back(WorkloadHooks::torx_heuristic());

    ThermalController controller(&nvml, g_config);
    HttpServer server(g_config.http_bind, g_config.http_port, http_handler);
    if (!server.start()) {
        std::cerr << "Failed to start HTTP server on port " << g_config.http_port << "\n";
        return 1;
    }

    while (g_running.load()) {
        auto samples = controller.tick();
        for (auto& s : samples) {
            WorkloadHooks::apply_all(s, hooks);
        }
        {
            std::lock_guard<std::mutex> lock(g_samples_mutex);
            g_samples = std::move(samples);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(g_config.poll_interval_ms));
    }

    server.stop();
    nvml.shutdown();
    std::cout << "Thermokernel daemon stopped.\n";
    return 0;
}
