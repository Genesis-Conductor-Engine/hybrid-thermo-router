# Thermokernel daemon

A lightweight C++ daemon that monitors `N` NVIDIA GPUs, controls fan curves, throttles power/clock when temperatures climb, and exposes Prometheus metrics and a JSON status API. It includes extensible workload hooks for Torx.ai and NVIDIA CUDA-Q co-location scenarios.

## Features

- Monitor all detected NVIDIA GPUs via NVML: temperature, fan speed, power, clocks, utilization, memory.
- Per-GPU configurable fan curves.
- Thermal throttling by power-limit and clock-offset rules.
- Prometheus-compatible metrics endpoint (`/metrics`).
- JSON status endpoint (`/api/status`) for the Hybrid Thermo Router web UI.
- Workload hint stubs for CUDA-Q and Torx.ai processes.
- Systemd unit file included.

## Build

Requires CMake, a C++17 compiler, and the NVIDIA driver (runtime NVML library). CUDA Toolkit is **not** required for the daemon itself; it uses NVML only.

```sh
cd daemon
mkdir -p build && cd build
cmake ..
make -j$(nproc)
```

## Run

```sh
./build/thermokernel config/thermokernel.conf
```

Endpoints:

- `http://localhost:9090/api/status` — JSON GPU status.
- `http://localhost:9090/metrics` — Prometheus metrics.

## Install as a system service

```sh
sudo make install
sudo systemctl daemon-reload
sudo systemctl enable --now thermokernel
```

## Configuration

See `config/thermokernel.conf`. Each `[gpu N]` section is optional; GPUs without a section use the first section as a template.

## Torx.ai / CUDA-Q hooks

The daemon applies heuristic workload tags that downstream dashboards can use. To add real process detection, extend `src/workload_hooks.cpp` or load a custom shared object via `workload_plugin_path`.
