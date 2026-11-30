import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { resolveServiceWorkerUrl, SERVICE_WORKER_PATH } from '../src/trusted-sw.ts';

const repoRoot = resolve(import.meta.dirname, '..');
const html = readFileSync(resolve(repoRoot, 'index.html'), 'utf8');
const mainTs = readFileSync(resolve(repoRoot, 'src/main.ts'), 'utf8');
const styleCss = readFileSync(resolve(repoRoot, 'src/style.css'), 'utf8');
const firebaseJson = JSON.parse(readFileSync(resolve(repoRoot, 'firebase.json'), 'utf8')) as {
  hosting: {
    public: string;
    rewrites: Array<{ source: string; destination: string }>;
    headers: Array<{ source: string; headers: Array<{ key: string; value: string }> }>;
  };
};

test('Trusted Types SW URL helper allows /sw.js and rejects other URLs', () => {
  assert.equal(resolveServiceWorkerUrl(SERVICE_WORKER_PATH, undefined), '/sw.js');
  assert.throws(() => resolveServiceWorkerUrl('/other.js', undefined), TypeError);
  assert.throws(() => resolveServiceWorkerUrl('https://evil.example/sw.js', undefined), TypeError);

  let createdCount = 0;
  let createdName = '';
  let capturedRules: { createScriptURL(input: string): string } | undefined;
  const mockTrustedTypes = {
    createPolicy(name: string, rules: { createScriptURL(input: string): string }) {
      createdCount += 1;
      if (createdCount > 1) {
        throw new TypeError(`Policy with name "${name}" already exists.`);
      }
      createdName = name;
      capturedRules = rules;
      return {
        createScriptURL(input: string) {
          return { __trustedScriptURL: rules.createScriptURL(input) };
        }
      };
    }
  };

  const result = resolveServiceWorkerUrl('/sw.js', mockTrustedTypes);
  const secondResult = resolveServiceWorkerUrl('/sw.js', mockTrustedTypes);
  assert.equal(createdCount, 1, 'policy must be memoized per factory so repeated calls do not throw');
  assert.equal(createdName, 'hybrid-thermo-sw');
  assert.deepEqual(result, { __trustedScriptURL: '/sw.js' });
  assert.deepEqual(secondResult, { __trustedScriptURL: '/sw.js' });
  assert.ok(capturedRules);
  assert.equal(capturedRules.createScriptURL('/sw.js'), '/sw.js');
  assert.throws(() => capturedRules!.createScriptURL('/evil.js'), TypeError);
  assert.throws(() => resolveServiceWorkerUrl('/evil.js', mockTrustedTypes), TypeError);
});

test('src/main.ts has zero raw HTML DOM sink writes, wires accessible validation errors, and sets aria-busy', () => {
  assert.doesNotMatch(mainTs, /\.(?:innerHTML|outerHTML)\b/);
  assert.doesNotMatch(mainTs, /\b(?:insertAdjacentHTML|document\.write|setHTMLUnsafe|eval)\b/);
  assert.match(mainTs, /setAttribute\('aria-busy',\s*'true'\)/);
  assert.match(mainTs, /removeAttribute\('aria-busy'\)/);
  assert.match(mainTs, /resolveServiceWorkerUrl/);
  assert.match(mainTs, /form\.noValidate\s*=\s*true/);
  assert.match(mainTs, /setCustomValidity\(/);
  assert.match(mainTs, /setAttribute\('aria-describedby',\s*`\$\{errorEl\.id\} \$\{hintId\}`\)/);
});

test('index.html declares text-scale, color-scheme, aligned theme-color, skip link, and valid landmarks', () => {
  assert.match(html, /<meta\s+name="text-scale"\s+content="scale">/);
  assert.match(html, /<meta\s+name="color-scheme"\s+content="light dark">/);
  assert.match(html, /<meta\s+name="theme-color"\s+content="#eef2f6"\s+media="\(prefers-color-scheme:\s*light\)">/);
  assert.match(html, /<meta\s+name="theme-color"\s+content="#0f172a"\s+media="\(prefers-color-scheme:\s*dark\)">/);
  assert.match(html, /<a\s+href="#workspace-heading"\s+class="skip-link visually-hidden">Skip to workspace<\/a>/);
  assert.match(html, /<h2\s+id="workspace-heading"\s+tabindex="-1">Request Workspace<\/h2>/);
  assert.doesNotMatch(html, /\son[a-z]+\s*=/i, 'no inline event handlers');
  assert.doesNotMatch(html, /<script(?![^>]*\bsrc=)[^>]*>/i, 'no inline scripts');

  // Topbar lives inside <header> landmark and <aside> is a top-level sibling of <main>
  assert.match(html, /<header\b[^>]*>[\s\S]*class="topbar"[\s\S]*<\/header>/);
  const mainMatch = html.match(/<main\b[^>]*>([\s\S]*?)<\/main>/);
  assert.ok(mainMatch, '<main> landmark must exist');
  assert.doesNotMatch(mainMatch[1], /<aside\b/, '<aside> must not be nested inside <main>');
  assert.doesNotMatch(html, /role="status"[^>]*aria-live="polite"/, 'avoid redundant aria-live="polite" on role="status"');
  assert.match(html, /id="prompt-error"/);
  assert.match(html, /id="image-error"/);
});

test('index.html form controls live inside #request-form with explicit labels and names', () => {
  const formMatch = html.match(/<form\s+id="request-form"[^>]*>([\s\S]*?)<\/form>/);
  assert.ok(formMatch, '#request-form must exist');
  const formHtml = formMatch[1];

  // Every <label> has an explicit `for` attribute and contains no nested form controls
  const labels = [...html.matchAll(/<label\b([^>]*)>([\s\S]*?)<\/label>/gi)];
  assert.ok(labels.length >= 7);
  for (const [, attrs, inner] of labels) {
    assert.match(attrs, /\bfor="[^"]+"/, `label missing explicit for: <label${attrs}>`);
    assert.doesNotMatch(inner, /<(?:input|select|textarea)\b/i, `label must not wrap control: ${inner}`);
  }

  for (const id of ['execution', 'power', 'private', 'offline', 'device', 'prompt', 'image']) {
    assert.match(formHtml, new RegExp(`id="${id}"`), `control #${id} must be inside #request-form`);
    assert.match(formHtml, new RegExp(`<label\\s+for="${id}"`), `control #${id} must have explicit <label for="${id}">`);
    assert.match(formHtml, new RegExp(`id="${id}"[^>]*name="${id}"|name="${id}"[^>]*id="${id}"`), `control #${id} must have a name attribute`);
  }

  // Firebase option starts disabled by default until main.ts verifies config
  assert.match(formHtml, /<option\s+value="FIREBASE"\s+id="execution-firebase"\s+disabled>/);

  // Fieldset starts with legend as first child
  assert.match(formHtml, /<fieldset\b[^>]*>\s*<legend>/);

  // Every button in form has an explicit type attribute
  const buttons = [...formHtml.matchAll(/<button\b([^>]*)>/g)];
  assert.ok(buttons.length >= 4);
  for (const [, attrs] of buttons) {
    assert.match(attrs, /\btype="(?:submit|button)"/, `button missing explicit type: <button${attrs}>`);
  }
});

test('src/style.css respects OS text scale, supports light/dark schemes, and expands coarse targets', () => {
  // No root/html font-size override
  const rootBlocks = [...styleCss.matchAll(/(?::root|html)\s*\{([^}]*)\}/g)];
  assert.ok(rootBlocks.length > 0);
  for (const [, body] of rootBlocks) {
    assert.doesNotMatch(body, /\bfont-size\s*:/, 'do not override font-size on :root or html');
  }

  assert.match(styleCss, /color-scheme:\s*light dark;/);
  assert.match(styleCss, /@media\s*\(prefers-color-scheme:\s*dark\)/);
  assert.match(styleCss, /@supports\s*\(color:\s*light-dark\(white,\s*black\)\)/);
  assert.match(styleCss, /\.visually-hidden:where\(:not\(:focus-within,\s*:active\)\)/);
  assert.match(styleCss, /clip-path:\s*inset\(50%\)/);
  assert.doesNotMatch(styleCss, /\bclip:\s*rect\(/);
  assert.match(styleCss, /@media\s*\(pointer:\s*coarse\)/);
  assert.match(styleCss, /font-size:\s*max\(1rem,\s*1em\)/);
  assert.match(styleCss, /:focus-visible\s*\{[^}]*outline:/);
  // Scalable em breakpoints instead of fixed px max-width media queries
  assert.doesNotMatch(styleCss, /@media\s*\(max-width:\s*\d+px\)/);
});

test('firebase.json configures baseline security headers and preserves /sw.js no-cache', () => {
  assert.equal(firebaseJson.hosting.public, 'dist');
  const globalBlock = firebaseJson.hosting.headers.find(entry => entry.source === '**');
  const swBlock = firebaseJson.hosting.headers.find(entry => entry.source === '/sw.js');
  assert.ok(globalBlock, 'global ** header rule must exist');
  assert.ok(swBlock, '/sw.js header rule must exist');

  const headers = new Map(globalBlock.headers.map(h => [h.key, h.value]));
  const csp = headers.get('Content-Security-Policy') ?? '';
  assert.match(csp, /\bobject-src 'none'/);
  assert.match(csp, /\bbase-uri 'none'/);
  assert.match(csp, /\bframe-ancestors 'none'/);
  assert.match(csp, /\bform-action 'self'/);
  assert.match(csp, /\bworker-src 'self'/);
  assert.match(csp, /\bscript-src 'self' https:\/\/www\.google\.com\/recaptcha\/ https:\/\/www\.gstatic\.com\/recaptcha\/ 'report-sample'/);
  assert.doesNotMatch(csp, /script-src[^;]*(?:'unsafe-inline'|'unsafe-eval')/);
  assert.match(csp, /\bimg-src[^;]*https:\/\/www\.google\.com\/recaptcha\//);
  assert.match(csp, /\bimg-src[^;]*https:\/\/www\.gstatic\.com\/recaptcha\//);
  assert.match(csp, /\bconnect-src[^;]*https:\/\/firebasevertexai\.googleapis\.com/);
  assert.match(csp, /\bconnect-src[^;]*https:\/\/content-firebaseappcheck\.googleapis\.com/);
  assert.match(csp, /\bconnect-src[^;]*\bdata:/);

  assert.equal(headers.get('Content-Security-Policy-Report-Only'), "require-trusted-types-for 'script'");
  assert.equal(headers.get('X-Content-Type-Options'), 'nosniff');
  assert.equal(headers.get('Referrer-Policy'), 'strict-origin-when-cross-origin');
  assert.equal(headers.get('Permissions-Policy'), 'camera=(), geolocation=(), microphone=()');
  assert.equal(headers.get('X-Frame-Options'), 'DENY');
  assert.equal(headers.get('Cross-Origin-Opener-Policy'), 'same-origin-allow-popups');
  assert.equal(headers.get('Cross-Origin-Resource-Policy'), 'same-origin');
  assert.match(headers.get('Strict-Transport-Security') ?? '', /^max-age=\d+/);

  const swHeaders = new Map(swBlock.headers.map(h => [h.key, h.value]));
  assert.equal(swHeaders.get('Cache-Control'), 'no-cache');
});
