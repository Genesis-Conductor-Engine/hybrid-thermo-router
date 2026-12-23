import type { GpuSample, GpuStatus } from './types/gpu';

const DAEMON_BASE = import.meta.env.VITE_THERMOKERNEL_URL ?? '';
const POLL_MS = 2000;

export class GpuMonitor {
  private abort: AbortController | null = null;
  private onUpdate: (samples: GpuSample[]) => void;
  private onError: (message: string) => void;

  constructor(onUpdate: (samples: GpuSample[]) => void, onError: (message: string) => void) {
    this.onUpdate = onUpdate;
    this.onError = onError;
  }

  start() {
    this.stop();
    this.abort = new AbortController();
    this.poll();
    this.schedule();
  }

  stop() {
    this.abort?.abort();
    this.abort = null;
  }

  private schedule() {
    if (!this.abort) return;
    setTimeout(() => {
      if (!this.abort) return;
      this.poll().finally(() => this.schedule());
    }, POLL_MS);
  }

  private async poll() {
    try {
      const res = await fetch(`${DAEMON_BASE}/api/status`, {
        signal: this.abort?.signal,
        headers: { Accept: 'application/json' }
      });
      if (!res.ok) throw new Error(`HTTP ${res.status}`);
      const data: GpuStatus = await res.json();
      this.onUpdate(data.gpus);
    } catch (err) {
      if (err instanceof Error && err.name === 'AbortError') return;
      this.onError(err instanceof Error ? err.message : String(err));
    }
  }
}
