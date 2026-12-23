export interface GpuSample {
  index: number;
  name: string;
  temperature_c: number;
  fan_speed_pct: number;
  fan_rpm: number;
  fan_control_active: boolean;
  power_draw_w: number;
  power_limit_w: number;
  current_power_limit_w: number;
  gpu_utilization_pct: number;
  memory_utilization_pct: number;
  memory_used_mb: number;
  memory_total_mb: number;
  sm_clock_mhz: number;
  mem_clock_mhz: number;
  current_clock_offset_mhz: number;
  throttle_active: boolean;
  workload_tag: string;
}

export interface GpuStatus {
  gpus: GpuSample[];
}
