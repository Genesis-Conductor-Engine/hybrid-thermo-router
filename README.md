# Hybrid Thermo Router

A #BuildHybridAI 2026 entry by Igor Holt. A web workspace that keeps short or private prompts on-device with Gemini Nano when it is available, and sends long text or images to a cloud Gemini model through Firebase AI Logic. A live trace shows the requested mode, the actual `inferenceSource`, wall latency, and uncalibrated energy and cost estimates.

- Live app: https://hybrid-thermo-router.web.app/
- Demo video: https://youtu.be/bUADrZR6Jqg
- Devpost: https://devpost.com/software/hybrid-thermo-router
- License: Apache-2.0 (`LICENSE`)

## Run without Firebase

```sh
npm ci
npm run dev
```

Open the local Vite URL. Default **MOCK** uses deterministic fixtures, not an AI model, and makes no Firebase or model requests. Try short text; untick “Mock Nano available” to simulate cloud fallback; enable Private to see fail-closed behavior; load the long example to see cloud escalation. Every simulated source and output is labeled. Network and power simulation controls are labeled separately from detected state.

## Build and tests

```sh
npm run build
npm test
npm run test:browser
```

Built and tested with Node 24.22.1, npm 11.21.1, Vite 8.3.7, TypeScript 7.0.2, and Firebase 13.2.0. Use Node 22.12+ or 24. Sixteen unit tests cover routing, App Check env selection, mock fixtures, the Trusted Types service-worker policy, the Hosting security headers, and accessibility markup. Two local Chrome browser tests cover the mock flow and a true network-offline reload of the built app. They use the Chrome binary at `/usr/bin/google-chrome` set in `playwright.config.ts`; change that path on macOS or Windows. They start and stop a localhost preview server automatically.

For built offline mock testing: `npm run preview`, visit once online, wait for service-worker installation, reload once to take control, disconnect the network, then reload again. The public app assets are precached locally. No Firebase configuration, credentials, or model is required. First-ever offline visits cannot download an uncached app. `npm run dev` is not the offline-cache test target.

## Real Firebase mode

1. Create a Firebase project and register a Web app. Copy `.env.example` to `.env.local` (git-ignored) and fill in the `VITE_FIREBASE_*` values from the web app's config.
2. In the Firebase console, open **AI Logic** and enable the **Gemini Developer API**. The no-cost Spark plan is enough for the default model.
3. Set up **App Check** for the web app with reCAPTCHA Enterprise (default, `VITE_APP_CHECK_PROVIDER=enterprise`) or reCAPTCHA v3 (`VITE_APP_CHECK_PROVIDER=v3`). Put the public site key in `VITE_RECAPTCHA_SITE_KEY` (`VITE_RECAPTCHA_ENTERPRISE_SITE_KEY` is also accepted), then enforce App Check for Firebase AI Logic.
4. For local development without attestation, set `VITE_APP_CHECK_DEBUG=true`, register a debug token in the App Check console, and save it in the git-ignored file `.appcheck-debug-token` (or point the non-`VITE_` variable `APP_CHECK_DEBUG_TOKEN_FILE` at a file). The debug provider runs only in Vite development mode, and production builds ignore it. Never commit or ship a debug token, a service-account key, or a Gemini secret.
5. Optional: `VITE_CLOUD_MODEL` (default `gemini-3.5-flash-lite`) and `VITE_INPUT_USD_PER_MILLION` / `VITE_OUTPUT_USD_PER_MILLION` for cost estimates. Blank rates show cost as unknown, not zero.
6. Run `npm run dev`, select **Firebase**, then click **Prepare Nano** from a user gesture. On-device inference needs Chrome desktop 139+ with Gemini Nano available and its model downloaded. Without it, short public prompts fall back to the cloud and private prompts fail closed.
7. To host your own copy: `npm run build`, then `firebase deploy --only hosting` with the Firebase CLI. `.firebaserc` targets the project `hybrid-thermo-router`; change it to your own project ID.

Every real generation is `generateContent()` via `firebase/ai`. The app never directly generates with Chrome's `LanguageModel` or calls another model provider. `PREFER_ON_DEVICE` permits SDK cloud fallback for short public prompts; Private, battery, or offline forces `ONLY_ON_DEVICE`. Long (>1,200 characters) or JPEG/PNG image tasks use `ONLY_IN_CLOUD` only when policy permits; otherwise they are blocked. File cap: 4 MiB. Character thresholds are not exact token limits. Power detection may be unavailable and is displayed as unknown. Network and power are checked before dispatch; no ongoing guarantee is made after a request has already started.

The trace displays the actual SDK source, normalized to `ON_DEVICE` / `IN_CLOUD` (SDK values `on_device` / `in_cloud`), not an assumed source from the requested mode. Failure or missing source is `UNKNOWN`; errors do not silently become mock results. Local-only forbids sending prompt contents to the cloud; App Check or SDK metadata can still use the network. Offline real inference additionally needs a preloaded Nano model and validated runtime session behavior.

Recorded results, including real `ON_DEVICE` runs on Chrome 157 and `IN_CLOUD` runs with App Check, are in the Devpost write-up.

## Estimates — not efficiency measurements

- Energy: assumed **10 W local / 2 W client cloud-waiting × wall seconds / 3,600 = Wh**. Uncalibrated illustrative client-only assumptions; includes waiting and excludes server energy, network infrastructure, model downloads, and embodied energy. No energy-saving, carbon, or battery-efficiency claim is supported.
- Provider cost: text characters/4 rounded up × configured verified USD per million tokens. Blank rates mean **unknown**, not zero. Images, hidden tokens, quotas, and pricing tiers are not modeled. Local provider inference fee is $0, not zero operating cost.
- Mock latency measures fixture execution only; its source and energy figures are hypothetical, not inference evidence.

No raw prompts, images, or answers are written to persistent storage or trace exports. The trace is memory-only (last 30), with safe text output and sanitized errors. The service worker caches public static assets only, not requests or responses.

## Thermokernel GPU daemon

The repository now includes a C++ NVIDIA GPU thermal daemon in `daemon/`. It monitors N GPUs via NVML, applies configurable fan curves, throttles power/clock at high temperatures, and exposes both a JSON status endpoint and Prometheus metrics. A live GPU monitor panel is integrated into the web UI.

### Build the daemon

```sh
cd daemon
mkdir -p build && cd build
cmake ..
make -j$(nproc)
```

> The container used for development has clang++ misconfigured for libstdc++; if `cmake` fails with `cannot find -lstdc++`, run `CXX=/usr/bin/g++ cmake ..` instead.

### Run the daemon

```sh
./daemon/build/thermokernel daemon/config/thermokernel.conf
```

### Web UI integration

- `http://localhost:9090/api/status` — JSON GPU status.
- `http://localhost:9090/metrics` — Prometheus metrics.

During `npm run dev`, Vite proxies `/api/status` and `/metrics` to the daemon. The GPU monitor panel polls `/api/status` every 2 seconds. Set `VITE_THERMOKERNEL_URL` to override the daemon origin in production builds.

### Torx.ai / CUDA-Q hooks

The daemon includes extensible workload hints for Torx.ai and NVIDIA CUDA-Q. Real process detection can be added in `daemon/src/workload_hooks.cpp` or loaded as a shared object via `workload_plugin_path` in the config.

### Colab / Kaggle

See `daemon/notebooks/colab_kaggle_setup.ipynb` for a notebook that installs build tools, compiles the daemon, runs it in the background, and polls it from Python.

## Files

`src/router.ts`: pure policy. `firebase-adapter.ts`: lazy real SDK adapter and App Check (Enterprise or v3). `mock.ts`: fixture adapter. `estimates.ts`: explicit estimation method. `trusted-sw.ts`: Trusted Types policy that allows only the first-party `/sw.js` service-worker URL. `main.ts`: workspace, routing explanation, trace UI, and GPU monitor. `firebase.json`: Hosting config for `dist`, with security headers on every route and no-cache for `/sw.js`.

## Work before and during the submission period

Before the submission period (before Nov 11, 2026, 1:30 PM PT): the scaffold and router (Nov 10), App Check Enterprise or v3 support, hybrid SDK alignment and UI polish (Nov 10), and the Firebase Hosting alias (Nov 11).

During the submission period: a Trusted Types policy for service-worker registration (`src/trusted-sw.ts`); nine security headers on every route in `firebase.json` (Content-Security-Policy with a Trusted Types report-only policy, HSTS, COOP, CORP, Permissions-Policy, Referrer-Policy, X-Content-Type-Options, X-Frame-Options); removal of raw HTML DOM writes from `src/main.ts` and `aria-busy` while a request runs; a skip link, explicit labels and names on form controls, accessible validation errors, OS text scaling, light and dark color schemes, and larger touch targets; six new tests (`tests/web-guidance.test.ts`); and this README.

License: Apache-2.0 (`LICENSE`), copyright 2026 Igor Holt.
