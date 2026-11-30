export const SERVICE_WORKER_PATH = '/sw.js';

export interface TrustedScriptURLPolicyLike {
  createScriptURL(input: string): unknown;
}

export interface TrustedTypesPolicyFactoryLike {
  createPolicy(
    name: string,
    rules: { createScriptURL(input: string): string }
  ): TrustedScriptURLPolicyLike;
}

const policyCache = new WeakMap<TrustedTypesPolicyFactoryLike, TrustedScriptURLPolicyLike>();

/**
 * Validates the exact first-party Service Worker script path and wraps it in a
 * narrow Trusted Types ScriptURL policy when the browser supports Trusted Types.
 * Memoizes the policy per factory so repeated calls never throw duplicate-policy errors.
 */
export function resolveServiceWorkerUrl(
  url: string,
  trustedTypes?: TrustedTypesPolicyFactoryLike
): string | unknown {
  if (url !== SERVICE_WORKER_PATH) {
    throw new TypeError(`Disallowed service worker URL: ${url}`);
  }
  if (!trustedTypes) return url;
  let policy = policyCache.get(trustedTypes);
  if (!policy) {
    policy = trustedTypes.createPolicy('hybrid-thermo-sw', {
      createScriptURL(input: string) {
        if (input !== SERVICE_WORKER_PATH) {
          throw new TypeError(`Disallowed service worker URL: ${input}`);
        }
        return input;
      }
    });
    policyCache.set(trustedTypes, policy);
  }
  return policy.createScriptURL(url);
}
