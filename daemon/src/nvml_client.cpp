#include "nvml_client.h"

#include <cmath>
#include <cstring>

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace thermokernel {

// NVML type stubs loaded dynamically so the daemon can compile on systems
// without the development headers, as long as libnvidia-ml.so is present.
typedef void* nvmlDevice_t;
enum nvmlReturn_t {
    NVML_SUCCESS = 0,
    NVML_ERROR_NOT_SUPPORTED = 3,
    NVML_ERROR_GPU_IS_LOST = 6
};

struct nvmlUtilization_t {
    unsigned int gpu;
    unsigned int memory;
};

struct nvmlMemory_t {
    unsigned long long total;
    unsigned long long free;
    unsigned long long used;
};

using pfn_nvmlInit = nvmlReturn_t (*)(void);
using pfn_nvmlShutdown = nvmlReturn_t (*)(void);
using pfn_nvmlDeviceGetCount = nvmlReturn_t (*)(unsigned int*);
using pfn_nvmlDeviceGetHandleByIndex = nvmlReturn_t (*)(unsigned int, nvmlDevice_t*);
using pfn_nvmlDeviceGetName = nvmlReturn_t (*)(nvmlDevice_t, char*, unsigned int);
using pfn_nvmlDeviceGetTemperature = nvmlReturn_t (*)(nvmlDevice_t, int, unsigned int*);
using pfn_nvmlDeviceGetFanSpeed = nvmlReturn_t (*)(nvmlDevice_t, unsigned int*);
using pfn_nvmlDeviceGetPowerUsage = nvmlReturn_t (*)(nvmlDevice_t, unsigned int*);
using pfn_nvmlDeviceGetPowerManagementLimit = nvmlReturn_t (*)(nvmlDevice_t, unsigned int*);
using pfn_nvmlDeviceGetUtilizationRates = nvmlReturn_t (*)(nvmlDevice_t, nvmlUtilization_t*);
using pfn_nvmlDeviceGetMemoryInfo = nvmlReturn_t (*)(nvmlDevice_t, nvmlMemory_t*);
using pfn_nvmlDeviceGetClockInfo = nvmlReturn_t (*)(nvmlDevice_t, int, unsigned int*);
using pfn_nvmlDeviceGetFanSpeed_v2 = nvmlReturn_t (*)(nvmlDevice_t, unsigned int, unsigned int*);
using pfn_nvmlDeviceSetFanSpeed_v2 = nvmlReturn_t (*)(nvmlDevice_t, unsigned int, unsigned int);
using pfn_nvmlDeviceSetPowerManagementLimit = nvmlReturn_t (*)(nvmlDevice_t, unsigned int);
using pfn_nvmlDeviceSetGpcClkVfOffset = nvmlReturn_t (*)(nvmlDevice_t, int);
using pfn_nvmlDeviceGetGpcClkVfOffset = nvmlReturn_t (*)(nvmlDevice_t, int*);

#define NVML_TEMPERATURE_GPU 0
#define NVML_CLOCK_SM 1
#define NVML_CLOCK_MEM 2

struct NvmlApi {
    void* lib{nullptr};
    pfn_nvmlInit init{nullptr};
    pfn_nvmlShutdown shutdown{nullptr};
    pfn_nvmlDeviceGetCount get_count{nullptr};
    pfn_nvmlDeviceGetHandleByIndex get_handle{nullptr};
    pfn_nvmlDeviceGetName get_name{nullptr};
    pfn_nvmlDeviceGetTemperature get_temp{nullptr};
    pfn_nvmlDeviceGetFanSpeed get_fan{nullptr};
    pfn_nvmlDeviceGetPowerUsage get_power{nullptr};
    pfn_nvmlDeviceGetPowerManagementLimit get_power_limit{nullptr};
    pfn_nvmlDeviceGetUtilizationRates get_util{nullptr};
    pfn_nvmlDeviceGetMemoryInfo get_mem{nullptr};
    pfn_nvmlDeviceGetClockInfo get_clock{nullptr};
    pfn_nvmlDeviceGetFanSpeed_v2 get_fan_v2{nullptr};
    pfn_nvmlDeviceSetFanSpeed_v2 set_fan_v2{nullptr};
    pfn_nvmlDeviceSetPowerManagementLimit set_power_limit{nullptr};
    pfn_nvmlDeviceSetGpcClkVfOffset set_clk_offset{nullptr};
    pfn_nvmlDeviceGetGpcClkVfOffset get_clk_offset{nullptr};

    void* load_sym(const char* name) {
#ifdef _WIN32
        return GetProcAddress(static_cast<HMODULE>(lib), name);
#else
        return dlsym(lib, name);
#endif
    }
};

static NvmlApi g_api;

static void* open_nvml() {
#ifdef _WIN32
    return LoadLibraryA("nvml.dll");
#else
    void* lib = dlopen("libnvidia-ml.so.1", RTLD_LAZY);
    if (!lib) lib = dlopen("libnvidia-ml.so", RTLD_LAZY);
    return lib;
#endif
}

NvmlClient::NvmlClient() = default;
NvmlClient::~NvmlClient() { shutdown(); }

bool NvmlClient::init() {
    g_api.lib = open_nvml();
    if (!g_api.lib) return false;

    g_api.init = reinterpret_cast<pfn_nvmlInit>(g_api.load_sym("nvmlInit_v2"));
    if (!g_api.init) g_api.init = reinterpret_cast<pfn_nvmlInit>(g_api.load_sym("nvmlInit"));
    g_api.shutdown = reinterpret_cast<pfn_nvmlShutdown>(g_api.load_sym("nvmlShutdown"));
    g_api.get_count = reinterpret_cast<pfn_nvmlDeviceGetCount>(g_api.load_sym("nvmlDeviceGetCount_v2"));
    if (!g_api.get_count) g_api.get_count = reinterpret_cast<pfn_nvmlDeviceGetCount>(g_api.load_sym("nvmlDeviceGetCount"));
    g_api.get_handle = reinterpret_cast<pfn_nvmlDeviceGetHandleByIndex>(g_api.load_sym("nvmlDeviceGetHandleByIndex_v2"));
    if (!g_api.get_handle) g_api.get_handle = reinterpret_cast<pfn_nvmlDeviceGetHandleByIndex>(g_api.load_sym("nvmlDeviceGetHandleByIndex"));
    g_api.get_name = reinterpret_cast<pfn_nvmlDeviceGetName>(g_api.load_sym("nvmlDeviceGetName"));
    g_api.get_temp = reinterpret_cast<pfn_nvmlDeviceGetTemperature>(g_api.load_sym("nvmlDeviceGetTemperature"));
    g_api.get_fan = reinterpret_cast<pfn_nvmlDeviceGetFanSpeed>(g_api.load_sym("nvmlDeviceGetFanSpeed"));
    g_api.get_power = reinterpret_cast<pfn_nvmlDeviceGetPowerUsage>(g_api.load_sym("nvmlDeviceGetPowerUsage"));
    g_api.get_power_limit = reinterpret_cast<pfn_nvmlDeviceGetPowerManagementLimit>(g_api.load_sym("nvmlDeviceGetPowerManagementLimit"));
    g_api.get_util = reinterpret_cast<pfn_nvmlDeviceGetUtilizationRates>(g_api.load_sym("nvmlDeviceGetUtilizationRates"));
    g_api.get_mem = reinterpret_cast<pfn_nvmlDeviceGetMemoryInfo>(g_api.load_sym("nvmlDeviceGetMemoryInfo"));
    g_api.get_clock = reinterpret_cast<pfn_nvmlDeviceGetClockInfo>(g_api.load_sym("nvmlDeviceGetClockInfo"));
    g_api.get_fan_v2 = reinterpret_cast<pfn_nvmlDeviceGetFanSpeed_v2>(g_api.load_sym("nvmlDeviceGetFanSpeed_v2"));
    g_api.set_fan_v2 = reinterpret_cast<pfn_nvmlDeviceSetFanSpeed_v2>(g_api.load_sym("nvmlDeviceSetFanSpeed_v2"));
    g_api.set_power_limit = reinterpret_cast<pfn_nvmlDeviceSetPowerManagementLimit>(g_api.load_sym("nvmlDeviceSetPowerManagementLimit"));
    g_api.set_clk_offset = reinterpret_cast<pfn_nvmlDeviceSetGpcClkVfOffset>(g_api.load_sym("nvmlDeviceSetGpcClkVfOffset"));
    g_api.get_clk_offset = reinterpret_cast<pfn_nvmlDeviceGetGpcClkVfOffset>(g_api.load_sym("nvmlDeviceGetGpcClkVfOffset"));

    if (!g_api.init || g_api.init() != NVML_SUCCESS) {
        shutdown();
        return false;
    }
    initialized_ = true;
    device_count();
    return true;
}

void NvmlClient::shutdown() {
    if (initialized_ && g_api.shutdown) g_api.shutdown();
    initialized_ = false;
    count_ = 0;
    if (g_api.lib) {
#ifdef _WIN32
        FreeLibrary(static_cast<HMODULE>(g_api.lib));
#else
        dlclose(g_api.lib);
#endif
        g_api.lib = nullptr;
    }
}

int NvmlClient::device_count() const {
    if (!initialized_ || !g_api.get_count) return 0;
    unsigned int n = 0;
    if (g_api.get_count(&n) != NVML_SUCCESS) return 0;
    const_cast<NvmlClient*>(this)->count_ = std::min<int>(n, 16);
    for (int i = 0; i < count_; ++i) {
        nvmlDevice_t dev;
        if (g_api.get_handle(i, &dev) == NVML_SUCCESS) {
            const_cast<NvmlClient*>(this)->devices_[i] = dev;
        }
    }
    return count_;
}

std::vector<GpuSample> NvmlClient::sample_all() {
    std::vector<GpuSample> samples;
    if (!initialized_) return samples;
    int n = device_count();
    for (int i = 0; i < n; ++i) {
        nvmlDevice_t dev = devices_[i];
        GpuSample s;
        s.index = i;
        char name[96] = {};
        if (g_api.get_name) g_api.get_name(dev, name, sizeof(name));
        s.name = name;
        unsigned int temp = 0;
        if (g_api.get_temp) g_api.get_temp(dev, NVML_TEMPERATURE_GPU, &temp);
        s.temperature_c = static_cast<int>(temp);
        unsigned int fan = 0;
        if (g_api.get_fan_v2) {
            if (g_api.get_fan_v2(dev, 0, &fan) != NVML_SUCCESS) fan = 0;
        } else if (g_api.get_fan) {
            g_api.get_fan(dev, &fan);
        }
        s.fan_speed_pct = static_cast<int>(fan);
        unsigned int power = 0;
        if (g_api.get_power) g_api.get_power(dev, &power);
        s.power_draw_w = static_cast<int>(power / 1000);
        unsigned int pwr_lim = 0;
        if (g_api.get_power_limit) g_api.get_power_limit(dev, &pwr_lim);
        s.power_limit_w = static_cast<int>(pwr_lim / 1000);
        s.current_power_limit_w = s.power_limit_w;
        nvmlUtilization_t util{};
        if (g_api.get_util) {
            if (g_api.get_util(dev, &util) == NVML_SUCCESS) {
                s.gpu_utilization_pct = util.gpu;
                s.memory_utilization_pct = util.memory;
            }
        }
        nvmlMemory_t mem{};
        if (g_api.get_mem) {
            if (g_api.get_mem(dev, &mem) == NVML_SUCCESS) {
                s.memory_total_mb = static_cast<int>(mem.total / (1024 * 1024));
                s.memory_used_mb = static_cast<int>(mem.used / (1024 * 1024));
            }
        }
        unsigned int clk = 0;
        if (g_api.get_clock) {
            if (g_api.get_clock(dev, NVML_CLOCK_SM, &clk) == NVML_SUCCESS) s.sm_clock_mhz = clk;
            if (g_api.get_clock(dev, NVML_CLOCK_MEM, &clk) == NVML_SUCCESS) s.mem_clock_mhz = clk;
        }
        int offset = 0;
        if (g_api.get_clk_offset) {
            if (g_api.get_clk_offset(dev, &offset) == NVML_SUCCESS) s.current_clock_offset_mhz = offset;
        }
        samples.push_back(s);
    }
    return samples;
}

bool NvmlClient::set_fan_speed(int device_index, int pct) {
    if (!initialized_ || device_index < 0 || device_index >= count_ || !g_api.set_fan_v2) return false;
    return g_api.set_fan_v2(devices_[device_index], 0, static_cast<unsigned int>(pct)) == NVML_SUCCESS;
}

bool NvmlClient::set_power_limit(int device_index, int watts) {
    if (!initialized_ || device_index < 0 || device_index >= count_ || !g_api.set_power_limit) return false;
    return g_api.set_power_limit(devices_[device_index], static_cast<unsigned int>(watts * 1000)) == NVML_SUCCESS;
}

bool NvmlClient::set_clock_offset(int device_index, int offset_mhz) {
    if (!initialized_ || device_index < 0 || device_index >= count_ || !g_api.set_clk_offset) return false;
    return g_api.set_clk_offset(devices_[device_index], offset_mhz) == NVML_SUCCESS;
}

}  // namespace thermokernel
