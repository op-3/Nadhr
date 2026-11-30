// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Test helpers for Nadhr WebUI pages run outside the browser.

// GRIT placeholders become $1, $2... in order of appearance in the English
// text, as loadTimeData sees them in the browser.
function toLoadTimeData(text, order) {
  return text.replace(/<ph name="([^"]+)"\s*(\/>|>.*?<\/ph>)/g,
      (_, name) => '$' + (order.indexOf(name) + 1));
}

// Strings of one page, as loadTimeData would serve them. Reading a missing
// key throws, so a typo in the page fails the test.
export async function stringsFor(lang, page) {
  const all = await (await fetch('/resources/strings/nadhr_strings.json')).json();
  const table = {};
  for (const entry of Object.values(all)) {
    if (!(entry.pages || []).includes(page)) {
      continue;
    }
    const order = [...entry.en.matchAll(/<ph name="([^"]+)"/g)].map((m) => m[1]);
    table[entry.js] = toLoadTimeData(lang === 'en' ? entry.en : entry[lang], order);
  }
  return new Proxy(table, {
    get(target, key) {
      if (key === 'then') {
        return undefined;  // `await` probes for a thenable
      }
      if (typeof key !== 'string' || !(key in target)) {
        throw new Error(`missing string "${String(key)}" for page ${page}`);
      }
      return target[key];
    },
  });
}

const errors = [];

export function recordErrors() {
  window.addEventListener('error', (e) => errors.push(String(e.message)));
  window.addEventListener('unhandledrejection', (e) => errors.push(String(e.reason)));
}

// Publishes the result in the DOM, where the runner reads it with --dump-dom.
export function done(info) {
  const out = document.createElement('pre');
  out.id = 'test-result';
  out.hidden = true;
  out.textContent = JSON.stringify({errors, ...info});
  document.body.append(out);
  document.title = errors.length ? 'FAIL' : 'PASS';
}
