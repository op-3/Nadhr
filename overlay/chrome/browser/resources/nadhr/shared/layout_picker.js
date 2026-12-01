// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// <nadhr-layout-picker>: the browser layout gallery, used by Settings >
// Appearance and by first-run onboarding (one implementation for both).
//
// Five cards (Classic, Dynamic, Compact, Vertical, Focus), each a miniature
// of that layout, its name, and a radio indicator. Native radio inputs carry
// keyboard navigation (arrow keys) and accessibility; the selected card gets
// a lavender-blue outline. Plain DOM (no innerHTML: Trusted Types), styles in
// a constructed stylesheet, mirrored in right-to-left languages.
//
// Properties:
//   strings   {layoutClassic, layoutClassicDescription, ..., label}
//   value     selected nadhr::Layout value (number)
//   disabled  true when the layout is set by policy
// Event: 'layout-change' {detail: {value}} when the user picks a layout.

import {h, svg} from './dom.js';

// Values of nadhr::Layout (chrome/browser/nadhr/nadhr_pref_names.h), in
// display order. Persisted values: never renumber.
export const LAYOUTS = [
  {value: 0, name: 'Classic'},
  {value: 3, name: 'Dynamic'},
  {value: 4, name: 'Compact'},
  {value: 1, name: 'Vertical'},
  {value: 2, name: 'Focus'},
];
export const DEFAULT_LAYOUT = 4;  // Compact

const W = 120;
const H = 75;

function rect(x, y, width, height, fill, rx = 0, extra = {}) {
  return svg('rect', {x, y, width, height, rx, fill, ...extra});
}

function dot(cx, cy, r) {
  return svg('circle', {cx, cy, r, fill: 'var(--lp-shape)'});
}

// Fills: --lp-frame (window and tab strip), --lp-toolbar (active tab and
// toolbar), --lp-page (web content), --lp-shape / --lp-soft (controls).
const PREVIEWS = {
  // Three tabs on top, toolbar with back / forward / home and a separate
  // address field, bookmarks bar.
  Classic: () => [
    rect(6, 5, 30, 9, 'var(--lp-toolbar)', 2),
    rect(38, 6, 27, 7, 'var(--lp-soft)', 2),
    rect(67, 6, 27, 7, 'var(--lp-soft)', 2),
    rect(0, 14, W, 17, 'var(--lp-toolbar)'),
    dot(9, 19.5, 2), dot(16, 19.5, 2), dot(23, 19.5, 2),
    rect(29, 16.5, 85, 6, 'var(--lp-soft)', 1.5),
    rect(7, 26.5, 12, 2, 'var(--lp-soft)', 1),
    rect(22, 26.5, 12, 2, 'var(--lp-soft)', 1),
    rect(37, 26.5, 12, 2, 'var(--lp-soft)', 1),
    rect(0, 31, W, H - 31, 'var(--lp-page)'),
  ],
  // Rounded floating tabs, pill address bar, content inset with rounded
  // corners.
  Dynamic: () => [
    rect(6, 4.5, 32, 8, 'var(--lp-toolbar)', 4),
    rect(41, 4.5, 28, 8, 'var(--lp-soft)', 4),
    rect(72, 4.5, 24, 8, 'var(--lp-soft)', 4),
    dot(103, 8.5, 2),
    rect(0, 15, W, H - 15, 'var(--lp-toolbar)'),
    dot(9, 20, 1.8), dot(15.5, 20, 1.8),
    rect(22, 17, 92, 6, 'var(--lp-soft)', 3),
    rect(4, 26, W - 8, H - 30, 'var(--lp-page)', 4),
  ],
  // Thin chrome: small tabs and a slim toolbar, most of the window is page.
  Compact: () => [
    rect(4, 2.5, 20, 5, 'var(--lp-toolbar)', 1.5),
    rect(26, 3, 17, 4, 'var(--lp-soft)', 1.5),
    rect(45, 3, 17, 4, 'var(--lp-soft)', 1.5),
    rect(64, 3, 17, 4, 'var(--lp-soft)', 1.5),
    rect(0, 7.5, W, 6.5, 'var(--lp-toolbar)'),
    dot(5.5, 10.75, 1.3), dot(10, 10.75, 1.3),
    rect(15, 9.25, 100, 3, 'var(--lp-soft)', 1.5),
    rect(0, 14, W, H - 14, 'var(--lp-page)'),
  ],
  // Tab sidebar on the left, toolbar and page on the right.
  Vertical: () => [
    rect(4, 5, 22, 5, 'var(--lp-toolbar)', 1.5),
    rect(4, 13, 22, 5, 'var(--lp-soft)', 1.5),
    rect(4, 21, 22, 5, 'var(--lp-soft)', 1.5),
    rect(4, 29, 22, 5, 'var(--lp-soft)', 1.5),
    rect(4, 37, 22, 5, 'var(--lp-soft)', 1.5),
    rect(30, 0, W - 30, 11, 'var(--lp-toolbar)'),
    dot(35, 5.5, 1.8), dot(41, 5.5, 1.8),
    rect(46, 2.75, 70, 5.5, 'var(--lp-soft)', 1.5),
    rect(30, 11, W - 30, H - 11, 'var(--lp-page)'),
  ],
  // Almost all page: a narrow tab rail and a hidden toolbar (dashed) that
  // slides in from the top edge.
  Focus: () => [
    rect(2, 5, 5, 5, 'var(--lp-toolbar)', 1.5),
    rect(2, 13, 5, 5, 'var(--lp-soft)', 1.5),
    rect(2, 21, 5, 5, 'var(--lp-soft)', 1.5),
    rect(9, 0, W - 9, H, 'var(--lp-page)'),
    rect(13, 2, W - 17, 6, 'none', 1.5, {
      stroke: 'var(--lp-soft)', 'stroke-width': 0.8, 'stroke-dasharray': '2 1.5',
    }),
    rect(56, 1, 16, 1.5, 'var(--lp-shape)', 0.75),
  ],
};

export function layoutPreview(name) {
  return svg('svg', {
    viewBox: `0 0 ${W} ${H}`, class: 'miniature', 'aria-hidden': 'true',
    focusable: 'false', preserveAspectRatio: 'xMidYMid slice',
  }, rect(0, 0, W, H, 'var(--lp-frame)'), ...(PREVIEWS[name] || PREVIEWS.Compact)());
}

const CSS = `
:host {
  /* Light. */
  --lp-accent: #5560d4;
  --lp-frame: #dde0e6;
  --lp-toolbar: #f3f4f7;
  --lp-page: #ffffff;
  --lp-shape: #a7adb8;
  --lp-soft: #c9cdd5;
  --lp-border: #d5d8de;
  --lp-border-hover: #a7adb8;
  --lp-muted: #5f6368;
  --lp-text: #1f1f1f;
  color: var(--lp-text);
  container-type: inline-size;
  display: block;
}
@media (prefers-color-scheme: dark) {
  :host {
    --lp-accent: #a9b2ff;
    --lp-frame: #1a1b1e;
    --lp-toolbar: #2b2c30;
    --lp-page: #232427;
    --lp-shape: #6a6e76;
    --lp-soft: #45484e;
    --lp-border: #3c3f44;
    --lp-border-hover: #6a6e76;
    --lp-muted: #bdc1c6;
    --lp-text: #e3e3e3;
  }
}
fieldset { border: 0; margin: 0; min-width: 0; padding: 0; }
legend, .vh {
  clip-path: inset(50%); height: 1px; overflow: hidden; position: absolute;
  white-space: nowrap; width: 1px;
}
.grid {
  display: grid;
  gap: 18px 14px;
  grid-template-columns: repeat(2, minmax(0, 1fr));
}
@container (min-width: 400px) {
  .grid { grid-template-columns: repeat(3, minmax(0, 1fr)); }
}
@container (min-width: 600px) {
  .grid { grid-template-columns: repeat(5, minmax(0, 1fr)); }
}
.card {
  align-items: center;
  cursor: pointer;
  display: flex;
  flex-direction: column;
  gap: 8px;
  min-width: 0;
  position: relative;
}
input {
  height: 1px; margin: 0; opacity: 0; pointer-events: none; position: absolute;
  width: 1px;
}
.preview {
  aspect-ratio: 8 / 5;
  border-radius: 10px;
  box-shadow: 0 0 0 1px var(--lp-border);
  display: block;
  overflow: hidden;
  transition: box-shadow 120ms ease-out;
  width: 100%;
}
.miniature { display: block; height: 100%; width: 100%; }
:host(:dir(rtl)) .miniature { transform: scaleX(-1); }
.card:hover .preview { box-shadow: 0 0 0 1px var(--lp-border-hover); }
input:checked ~ .preview { box-shadow: 0 0 0 2px var(--lp-accent); }
input:focus-visible ~ .preview {
  outline: 2px solid var(--lp-accent);
  outline-offset: 4px;
}
.name {
  color: inherit;
  font-size: 13px;
  font-weight: 500;
  line-height: 18px;
  max-width: 100%;
  overflow: hidden;
  text-align: center;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.indicator {
  border: 2px solid var(--lp-shape);
  border-radius: 50%;
  box-sizing: border-box;
  height: 16px;
  width: 16px;
}
input:checked ~ .indicator {
  background: radial-gradient(circle, var(--lp-accent) 0 3.5px, transparent 4px);
  border-color: var(--lp-accent);
}
fieldset:disabled .card { cursor: default; }
fieldset:disabled .card:not(.selected) { opacity: 0.55; }
fieldset:disabled .card:hover .preview { box-shadow: 0 0 0 1px var(--lp-border); }
fieldset:disabled input:checked ~ .preview { box-shadow: 0 0 0 2px var(--lp-accent); }
.description {
  color: var(--lp-muted);
  font-size: 13px;
  line-height: 20px;
  margin: 14px 0 0;
  min-height: 20px;
  text-align: center;
}
@media (prefers-reduced-motion: reduce) {
  .preview { transition: none; }
}
@media (forced-colors: active) {
  input:checked ~ .preview { outline: 2px solid Highlight; outline-offset: 2px; }
  input:checked ~ .indicator { background: Highlight; border-color: Highlight; }
}
`;

let sheet = null;

function styles() {
  if (!sheet) {
    sheet = new CSSStyleSheet();
    sheet.replaceSync(CSS);
  }
  return sheet;
}

let instances = 0;

export class NadhrLayoutPicker extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode: 'open'}).adoptedStyleSheets = [styles()];
    this.name_ = `nadhr-layout-${++instances}`;
    this.strings_ = {};
    this.value_ = DEFAULT_LAYOUT;
    this.disabled_ = false;
    this.inputs_ = new Map();
    this.description_ = null;
    this.fieldset_ = null;
  }

  connectedCallback() {
    // Properties set before this element was defined (e.g. by Lit, before the
    // module loaded) shadow the accessors; move them onto them.
    for (const prop of ['strings', 'value', 'disabled']) {
      if (Object.prototype.hasOwnProperty.call(this, prop)) {
        const value = this[prop];
        delete this[prop];
        this[prop] = value;
      }
    }
    if (!this.fieldset_) {
      this.build_();
    }
  }

  get strings() { return this.strings_; }
  set strings(strings) {
    this.strings_ = strings || {};
    if (this.fieldset_) {
      this.build_();
    }
  }

  get value() { return this.value_; }
  set value(value) {
    this.value_ = Number(value);
    this.update_();
  }

  get disabled() { return this.disabled_; }
  set disabled(disabled) {
    this.disabled_ = !!disabled;
    this.update_();
  }

  build_() {
    const s = this.strings_;
    this.inputs_.clear();
    this.fieldset_ = h('fieldset', null,
        h('legend', null, s.label || ''),
        h('div', {class: 'grid'}, LAYOUTS.map(({value, name}) => {
          const descId = `${this.name_}-${value}-desc`;
          const input = h('input', {
            type: 'radio', name: this.name_, value: String(value),
            'aria-describedby': descId,
            onchange: () => this.pick_(value),
          });
          this.inputs_.set(value, input);
          return h('label', {class: 'card', dataset: {layout: name.toLowerCase()}},
              input,
              h('span', {class: 'preview'}, layoutPreview(name)),
              h('span', {class: 'name'}, s['layout' + name] || name),
              h('span', {class: 'indicator', 'aria-hidden': 'true'}),
              h('span', {class: 'vh', id: descId}, s[`layout${name}Description`] || ''));
        })));
    this.description_ = h('p', {class: 'description', 'aria-hidden': 'true'});
    this.shadowRoot.replaceChildren(this.fieldset_, this.description_);
    this.update_();
  }

  // Updates selection in place (re-creating the inputs would lose keyboard
  // focus while arrowing through the group).
  update_() {
    if (!this.fieldset_) {
      return;
    }
    this.fieldset_.disabled = this.disabled_;
    let selected = LAYOUTS.find((l) => l.value === this.value_);
    if (!selected) {
      selected = LAYOUTS.find((l) => l.value === DEFAULT_LAYOUT);
    }
    for (const [value, input] of this.inputs_) {
      input.checked = value === selected.value;
      input.closest('.card').classList.toggle('selected', input.checked);
    }
    this.description_.textContent =
        this.strings_[`layout${selected.name}Description`] || '';
  }

  pick_(value) {
    if (this.disabled_ || value === this.value_) {
      return;
    }
    this.value = value;
    this.dispatchEvent(new CustomEvent('layout-change', {
      bubbles: true, composed: true, detail: {value},
    }));
  }
}

if (!customElements.get('nadhr-layout-picker')) {
  customElements.define('nadhr-layout-picker', NadhrLayoutPicker);
}
