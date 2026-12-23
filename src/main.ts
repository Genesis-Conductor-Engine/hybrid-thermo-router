import './style.css';
import { chooseRoute, MAX_PROMPT_CHARS } from './router';
import { MockAdapter } from './mock';
import { estimate } from './estimates';
import { firebaseConfigured } from './firebase-config';
import { resolveServiceWorkerUrl, SERVICE_WORKER_PATH, type TrustedTypesPolicyFactoryLike } from './trusted-sw';
import { GpuMonitor } from './gpu-monitor';
import type { FirebaseAdapter } from './firebase-adapter';
import type { Context, Power, RequestInput, RouteDecision, Trace } from './types';
import type { GpuSample } from './types/gpu';

const el = <T extends HTMLElement>(id: string) => document.getElementById(id) as T;
const form = el<HTMLFormElement>('request-form');
form.noValidate = true;

const execution = el<HTMLSelectElement>('execution'), power = el<HTMLSelectElement>('power');
const firebaseOption = el<HTMLOptionElement>('execution-firebase');
firebaseOption.disabled = !firebaseConfigured;
firebaseOption.textContent = firebaseConfigured
  ? 'Firebase — real inference'
  : 'Firebase — real inference (config needed)';

const prompt = el<HTMLTextAreaElement>('prompt'), image = el<HTMLInputElement>('image');
const promptError = el<HTMLParagraphElement>('prompt-error'), imageError = el<HTMLParagraphElement>('image-error');
const privateBox = el<HTMLInputElement>('private'), offline = el<HTMLInputElement>('offline'), device = el<HTMLInputElement>('device');
const prepareButton = el<HTMLButtonElement>('prepare'), runButton = el<HTMLButtonElement>('run');
const longExampleButton = el<HTMLButtonElement>('long-example'), shortExampleButton = el<HTMLButtonElement>('short-example');
const status = el<HTMLParagraphElement>('status');

const PROMPT_ERROR_MSG = 'Enter 1–24,000 characters of nonempty text.';
const IMAGE_ERROR_MSG = 'Image validation failed. Choose a JPEG or PNG image up to 4 MiB.';

let actualPower: Power = 'unknown';
let firebase: FirebaseAdapter | undefined;
let promptEdited = false;
const traces: Trace[] = [];
const context = (): Context => ({ online: navigator.onLine && !offline.checked, private: privateBox.checked, power: power.value === 'auto' ? actualPower : power.value as Power });

function setText(node: HTMLElement, value: string) {
  if (node.textContent !== value) node.textContent = value;
}

function setFieldError(
  field: HTMLTextAreaElement | HTMLInputElement,
  errorEl: HTMLElement,
  hintId: string,
  message: string
) {
  field.setCustomValidity(message);
  field.setAttribute('aria-invalid', 'true');
  errorEl.textContent = `Error: ${message}`;
  errorEl.hidden = false;
  field.setAttribute('aria-describedby', `${errorEl.id} ${hintId}`);
}

function clearFieldError(
  field: HTMLTextAreaElement | HTMLInputElement,
  errorEl: HTMLElement,
  hintId: string
) {
  field.setCustomValidity('');
  field.removeAttribute('aria-invalid');
  errorEl.textContent = '';
  errorEl.hidden = true;
  field.setAttribute('aria-describedby', hintId);
}

function isValidImageFile(file: File): boolean {
  return ['image/jpeg', 'image/png'].includes(file.type) && file.size <= 4 * 1024 * 1024;
}

function getTrustedTypes(): TrustedTypesPolicyFactoryLike | undefined {
  return (window as Window & { trustedTypes?: TrustedTypesPolicyFactoryLike }).trustedTypes;
}

function routeExplanation(route: RouteDecision): string {
  if (route.blocked) return 'This request will not be sent. Shorten the text, remove the image, or relax a restriction.';
  if (route.mode === 'ONLY_ON_DEVICE') return 'On-device only. If Nano is unavailable, the request fails closed; the prompt is not sent to the cloud.';
  if (route.mode === 'ONLY_IN_CLOUD') return 'Explicit cloud route through Firebase AI Logic. The prompt leaves this device.';
  return 'Prefer on-device Nano. Firebase may fall back to the cloud if the local model is unavailable.';
}

function preview() {
  const ctx = context();
  const route = chooseRoute({ prompt: prompt.value, image: image.files?.length ? { data: '', mimeType: image.files[0].type } : undefined }, ctx);
  const box = el('route-preview');
  const mode = box.querySelector('.route-mode') as HTMLElement;
  const why = box.querySelector('.route-why') as HTMLElement;
  const means = box.querySelector('.route-means') as HTMLElement;
  setText(mode, route.blocked ? `BLOCKED · ${route.mode}` : route.mode);
  mode.classList.toggle('blocked', route.blocked);
  setText(why, route.reason);
  setText(means, routeExplanation(route));
  setText(el('environment'), `Network: ${ctx.online ? 'online' : 'offline'} · Power: ${ctx.power}${power.value !== 'auto' ? ' (simulated)' : ''} · Device capability is confirmed only by a real SDK response.`);
}

[power, privateBox, offline, device].forEach(input => input.addEventListener('input', preview));
prompt.addEventListener('input', () => {
  promptEdited = true;
  clearFieldError(prompt, promptError, 'prompt-hint');
  preview();
});
prompt.addEventListener('blur', event => {
  if (!promptEdited) return;
  const next = event.relatedTarget as HTMLElement | null;
  if (next === runButton || next === longExampleButton || next === shortExampleButton) return;
  if (!prompt.value.trim() || prompt.value.length > MAX_PROMPT_CHARS) {
    setFieldError(prompt, promptError, 'prompt-hint', PROMPT_ERROR_MSG);
  }
});
image.addEventListener('change', () => {
  const file = image.files?.[0];
  if (file && !isValidImageFile(file)) {
    setFieldError(image, imageError, 'image-hint', IMAGE_ERROR_MSG);
  } else {
    clearFieldError(image, imageError, 'image-hint');
  }
  preview();
});
window.addEventListener('online', preview); window.addEventListener('offline', preview);
interface Battery { charging: boolean; addEventListener(name: string, cb: () => void): void; }
const nav = navigator as Navigator & { getBattery?: () => Promise<Battery> };
if (nav.getBattery) nav.getBattery().then(battery => {
  const update = () => { actualPower = battery.charging ? 'plugged' : 'battery'; preview(); };
  update(); battery.addEventListener('chargingchange', update);
}).catch(() => preview());
execution.addEventListener('change', async () => {
  const live = execution.value === 'FIREBASE';
  el('mode-badge').textContent = live ? 'FIREBASE · REAL REQUESTS' : 'MOCK · NO AI RUNNING';
  el('mock-control').hidden = live;
  if (live && !firebase) {
    try {
      const { FirebaseAdapter } = await import('./firebase-adapter');
      firebase = new FirebaseAdapter();
      if (execution.value === 'FIREBASE') {
        status.textContent = 'Firebase ready. Prepare Nano from the button before short/local requests.';
      }
    } catch (error) {
      if (execution.value === 'FIREBASE') status.textContent = safeError(error);
    }
  } else status.textContent = live ? 'Firebase selected.' : 'Mock selected. No AI inference or network calls.';
});
prepareButton.addEventListener('click', async () => {
  if (prepareButton.disabled || runButton.disabled) return;
  if (execution.value !== 'FIREBASE' || !firebase) { status.textContent = 'Select configured Firebase mode first. Mock needs no model.'; return; }
  const restoreTarget = document.activeElement === prepareButton ? prepareButton : null;
  prepareButton.disabled = true;
  prepareButton.setAttribute('aria-busy', 'true');
  execution.disabled = true;
  runButton.disabled = true;
  try {
    await firebase.prepare(value => { el('preparation').textContent = `Nano download/initialization: ${Math.round(value * 100)}%`; });
    el('preparation').textContent = 'Nano initialization complete. Actual source comes from each response.';
  } catch (error) { el('preparation').textContent = safeError(error); }
  finally {
    prepareButton.disabled = false;
    prepareButton.removeAttribute('aria-busy');
    execution.disabled = false;
    runButton.disabled = false;
    if (restoreTarget && (!document.activeElement || document.activeElement === document.body)) {
      restoreTarget.focus();
    }
  }
});
function safeError(error: unknown) {
  // Do not show raw provider messages, which can contain prompt fragments or URLs.
  if (error instanceof Error && (error.message.startsWith('MOCK:') || error.message.startsWith('Click Prepare') || error.message.startsWith('Local initialization') || error.message.startsWith('Unexpected cloud') || error.message.startsWith('Firebase config') || error.message.startsWith('Image validation'))) return error.message;
  return 'Request failed. Check model readiness, connectivity, App Check, and quota. No automatic retry or mock substitution was made.';
}
async function readImage(): Promise<RequestInput['image']> {
  const file = image.files?.[0]; if (!file) return undefined;
  if (!isValidImageFile(file)) throw new Error(IMAGE_ERROR_MSG);
  const data = await new Promise<string>((resolve, reject) => { const reader = new FileReader(); reader.onload = () => resolve(String(reader.result).split(',')[1]); reader.onerror = reject; reader.readAsDataURL(file); });
  return { data, mimeType: file.type };
}
function rate(value: string | undefined): number | null { if (!value?.trim()) return null; const n = Number(value); return Number.isFinite(n) && n >= 0 ? n : null; }
function drawTraces() {
  const target = el('traces'); target.replaceChildren();
  for (const trace of traces) {
    const sourceClass = trace.inferenceSource === 'ON_DEVICE' ? 'source-on-device' : trace.inferenceSource === 'IN_CLOUD' ? 'source-in-cloud' : 'source-unknown';
    const card = document.createElement('article');
    card.className = `trace ${sourceClass} status-${trace.status}`;
    const heading = document.createElement('h3');
    const pill = document.createElement('span');
    pill.className = 'source-pill';
    const sourceLabel = `${trace.execution === 'MOCK' ? 'MOCK SIMULATED ' : ''}${trace.inferenceSource}`;
    pill.textContent = sourceLabel;
    heading.append(pill, document.createTextNode(` · ${trace.status}`));
    card.append(heading);
    const lines = [
      new Intl.DateTimeFormat('en-US', { timeZone: 'America/New_York', hour: 'numeric', minute: '2-digit', second: '2-digit' }).format(new Date(trace.timestamp)) + ' ET',
      `Requested: ${trace.requestedMode}`,
      `Actual source: ${sourceLabel}`,
      `Wall latency: ${trace.latencyMs.toFixed(1)} ms${trace.execution === 'MOCK' ? ' (fixture execution only)' : ''}`,
      `Routing decision: ${trace.routingReason}`
    ];
    if (trace.estimate) lines.push(`Client energy ESTIMATE: ${trace.estimate.clientWh.toExponential(2)} Wh`, `Provider cost ESTIMATE: ${trace.estimate.providerUsd === null ? 'unknown' : '$' + trace.estimate.providerUsd.toFixed(6)}`, trace.estimate.energyMethod, trace.estimate.costMethod);
    if (trace.error) lines.push(trace.error);
    for (const line of lines) { const row = document.createElement('p'); row.textContent = line; card.append(row); }
    target.append(card);
  }
}
form.addEventListener('submit', async event => {
  event.preventDefault();
  if (runButton.disabled) return;
  const restoreTarget = document.activeElement === runButton ? runButton : null;
  runButton.disabled = true;
  runButton.setAttribute('aria-busy', 'true');
  // Freeze visible controls for a request; recheck live network/power before dispatch.
  const controls = [execution, power, privateBox, offline, device, prepareButton, prompt, image, longExampleButton, shortExampleButton];
  controls.forEach(control => control.disabled = true);
  const start = performance.now();
  let input: RequestInput = { prompt: prompt.value };
  let route = chooseRoute({ ...input, image: image.files?.length ? { data: '', mimeType: image.files[0].type } : undefined }, context());
  const trace: Trace = { id: crypto.randomUUID(), timestamp: new Date().toISOString(), execution: execution.value as 'MOCK' | 'FIREBASE', requestedMode: route.mode, inferenceSource: 'UNKNOWN', latencyMs: 0, routingReason: route.reason, status: 'blocked', estimate: null };
  let invalidField: HTMLElement | null = null;
  try {
    if (route.blocked) {
      if (!input.prompt.trim() || input.prompt.length > MAX_PROMPT_CHARS) {
        setFieldError(prompt, promptError, 'prompt-hint', PROMPT_ERROR_MSG);
        invalidField = prompt;
      } else {
        clearFieldError(prompt, promptError, 'prompt-hint');
      }
      el('output').textContent = 'Not sent: ' + route.reason;
      status.textContent = 'Policy blocked this request.';
      return;
    }
    clearFieldError(prompt, promptError, 'prompt-hint');
    try {
      input.image = await readImage();
      clearFieldError(image, imageError, 'image-hint');
    } catch (error) {
      if (error instanceof Error && error.message.startsWith('Image validation')) {
        setFieldError(image, imageError, 'image-hint', error.message);
        invalidField = image;
      }
      throw error;
    }
    route = chooseRoute(input, context()); trace.requestedMode = route.mode; trace.routingReason = route.reason;
    if (route.blocked) { el('output').textContent = 'Not sent: ' + route.reason; status.textContent = 'Policy blocked this request.'; return; }
    trace.status = 'error'; status.textContent = `Running ${route.mode}… ${route.reason}`;
    const adapter = trace.execution === 'MOCK' ? new MockAdapter(device.checked) : firebase;
    if (!adapter) throw new Error('Firebase config unavailable');
    const result = await adapter.run(input, route); trace.latencyMs = performance.now() - start;
    trace.inferenceSource = result.source; trace.status = 'success';
    trace.estimate = estimate(input, result.text, result.source, trace.latencyMs, { input: rate(import.meta.env.VITE_INPUT_USD_PER_MILLION), output: rate(import.meta.env.VITE_OUTPUT_USD_PER_MILLION) });
    el('output').textContent = result.text;
    status.textContent = trace.execution === 'MOCK' ? 'Mock completed. Source and estimates are simulated; no model ran.' : `Firebase completed. SDK inferenceSource: ${result.source}.`;
  } catch (error) { trace.status = 'error'; trace.error = safeError(error); status.textContent = trace.error; el('output').textContent = trace.error; }
  finally {
    trace.latencyMs = performance.now() - start;
    traces.unshift(trace);
    traces.splice(30);
    drawTraces();
    runButton.disabled = false;
    runButton.removeAttribute('aria-busy');
    controls.forEach(control => control.disabled = false);
    preview();
    if (invalidField) {
      invalidField.focus();
    } else if (restoreTarget && (!document.activeElement || document.activeElement === document.body)) {
      restoreTarget.focus();
    }
  }
});
longExampleButton.addEventListener('click', () => {
  prompt.value = 'Summarize this maintenance log: ' + 'Sensor inspection passed. Seal replacement pending. Retest after calibration. '.repeat(24);
  clearFieldError(prompt, promptError, 'prompt-hint');
  preview();
});
shortExampleButton.addEventListener('click', () => {
  prompt.value = 'Summarize these notes: inspect sensor, replace seal, retest tomorrow.';
  image.value = '';
  clearFieldError(prompt, promptError, 'prompt-hint');
  clearFieldError(image, imageError, 'image-hint');
  preview();
});
el('export').addEventListener('click', () => {
  const url = URL.createObjectURL(new Blob([JSON.stringify({ note: 'No prompt/output included. MOCK records are simulated. Energy is an estimate, not measured.', traces }, null, 2)], { type: 'application/json' }));
  const a = document.createElement('a'); a.href = url; a.download = 'hybrid-thermo-trace.json'; a.click(); setTimeout(() => URL.revokeObjectURL(url), 1000);
});
if (import.meta.env.PROD && 'serviceWorker' in navigator) {
  const onSwError = () => { status.textContent += ' Offline asset cache unavailable; keep this page open for offline testing.'; };
  try {
    const swUrl = resolveServiceWorkerUrl(SERVICE_WORKER_PATH, getTrustedTypes());
    navigator.serviceWorker.register(swUrl as string).catch(onSwError);
  } catch {
    onSwError();
  }
}
preview();

const gpuCards = el('gpu-cards');
const gpuStatus = el('gpu-status');

function renderGpuCards(samples: GpuSample[]) {
  gpuCards.replaceChildren();
  if (!samples.length) {
    const empty = document.createElement('p');
    empty.className = 'empty';
    empty.textContent = 'No GPUs reported by the daemon.';
    gpuCards.append(empty);
    return;
  }
  for (const gpu of samples) {
    const card = document.createElement('article');
    card.className = 'gpu-card';
    const tempClass = gpu.temperature_c >= 85 ? 'temp-hot' : gpu.temperature_c >= 70 ? 'temp-warm' : 'temp-cool';
    const title = document.createElement('h3');
    title.textContent = `${gpu.name} · GPU ${gpu.index}`;
    if (gpu.workload_tag) {
      const tag = document.createElement('span');
      tag.className = 'workload-tag';
      tag.textContent = gpu.workload_tag;
      title.append(tag);
    }
    card.append(title);
    const grid = document.createElement('dl');
    grid.className = 'gpu-metrics';
    const rows = [
      ['Temp', `${gpu.temperature_c} °C`, tempClass],
      ['Fan', `${gpu.fan_speed_pct}%${gpu.fan_control_active ? ' · auto' : ''}`],
      ['Power', `${gpu.power_draw_w} / ${gpu.current_power_limit_w} W`],
      ['GPU util', `${gpu.gpu_utilization_pct}%`],
      ['Memory', `${gpu.memory_used_mb} / ${gpu.memory_total_mb} MB`],
      ['SM clock', `${gpu.sm_clock_mhz} MHz`],
      ['Throttle', gpu.throttle_active ? 'active' : 'off', gpu.throttle_active ? 'throttle-on' : '']
    ];
    for (const [label, value, cls] of rows) {
      const dt = document.createElement('dt');
      dt.textContent = label;
      const dd = document.createElement('dd');
      dd.textContent = value;
      if (cls) dd.className = cls;
      grid.append(dt, dd);
    }
    card.append(grid);
    gpuCards.append(card);
  }
}

const gpuMonitor = new GpuMonitor(
  samples => {
    gpuStatus.textContent = `Last update: ${new Date().toLocaleTimeString()} · ${samples.length} GPU(s)`;
    renderGpuCards(samples);
  },
  err => {
    gpuStatus.textContent = `Daemon unavailable: ${err}. Set VITE_THERMOKERNEL_URL or run the daemon locally.`;
  }
);
gpuMonitor.start();
