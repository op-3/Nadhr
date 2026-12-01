// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// <nadhr-settings-home>: the Nadhr Settings home page, shown at
// chrome://settings (no section). A heading and one card per settings area.
// Navigation stays with the Settings router: a card for a settings section
// is a link to its path, and a plain click fires 'nadhr-settings-navigate'
// {detail: {path}} instead of loading the page again (settings_main.ts
// navigates). Pages outside Settings (extensions, policies) open in a new tab.
//
// Properties:
//   heading, subtitle  strings
//   items  [{id, path, title, description, external}] (only areas that exist)
// Settings search: searchContents() reports no matches, so the home page
// hides while results are shown.

import {h, svg} from './dom.js';

// 24 x 24 line icons, drawn with currentColor.
const ICONS = {
  appearance: ['M12 3a9 9 0 1 0 0 18c1 0 1.6-.8 1.6-1.6 0-.5-.2-.8-.4-1.1-.3-.3-.4-.7-.4-1.1 0-.9.7-1.6 1.6-1.6H16a5 5 0 0 0 5-5c0-4.1-4-7.6-9-7.6Z',
    'M7.5 11.5h.01', 'M10 7.5h.01', 'M14.5 7.5h.01', 'M17 11h.01'],
  privacy: ['M12 3 5 6v5c0 4.5 3 8.3 7 9.5 4-1.2 7-5 7-9.5V6l-7-3Z', 'm9 12 2 2 4-4'],
  performance: ['M4.5 17a8 8 0 1 1 15 0', 'm12 13 3.5-4'],
  search: ['M10.5 4a6.5 6.5 0 1 0 0 13 6.5 6.5 0 0 0 0-13Z', 'm20 20-4.8-4.8'],
  profiles: ['M12 4a4 4 0 1 0 0 8 4 4 0 0 0 0-8Z', 'M4.5 20a7.5 7.5 0 0 1 15 0'],
  extensions: ['M5 5h6v6H5z', 'M13 5h6v6h-6z', 'M5 13h6v6H5z', 'M13 13h6v6h-6z'],
  downloads: ['M12 4v11', 'm7 10 5 5 5-5', 'M5 20h14'],
  languages: ['M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18Z', 'M3.5 9h17', 'M3.5 15h17',
    'M12 3c2.3 2.4 3.5 5.4 3.5 9s-1.2 6.6-3.5 9c-2.3-2.4-3.5-5.4-3.5-9S9.7 5.4 12 3Z'],
  accessibility: ['M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18Z', 'M12 7.5h.01', 'M8 10l4 1 4-1',
    'M12 11v3l-2 3.5', 'm12 14 2 3.5'],
  system: ['M4 7h10', 'M18 7h2', 'M16 5v4', 'M4 17h4', 'M12 17h8', 'M10 15v4'],
  policies: ['M4 20V6l8-3 8 3v14', 'M9 20v-5h6v5', 'M8 9h.01', 'M12 9h.01', 'M16 9h.01',
    'M3 20h18'],
  about: ['M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18Z', 'M12 11v5', 'M12 8h.01'],
};

function icon(id) {
  return svg('svg', {viewBox: '0 0 24 24', class: 'icon', 'aria-hidden': 'true',
    focusable: 'false'},
      (ICONS[id] || ICONS.about).map((d) => svg('path', {d})));
}

const CSS = `
:host {
  --sh-accent: #5560d4;
  --sh-card: #ffffff;
  --sh-card-hover: #f5f6f8;
  --sh-border: #e1e3e8;
  --sh-icon-bg: #eceefb;
  --sh-muted: #5f6368;
  --sh-text: #1f1f1f;
  color: var(--sh-text);
  container-type: inline-size;
  display: block;
  padding: 8px 0 32px;
}
@media (prefers-color-scheme: dark) {
  :host {
    --sh-accent: #a9b2ff;
    --sh-card: #292a2d;
    --sh-card-hover: #303134;
    --sh-border: #3c3f44;
    --sh-icon-bg: #33354a;
    --sh-muted: #bdc1c6;
    --sh-text: #e3e3e3;
  }
}
header {
  align-items: center;
  display: flex;
  gap: 14px;
  margin: 8px 0 24px;
}
.mark {
  align-items: center;
  background: var(--sh-accent);
  border-radius: 12px;
  color: #ffffff;
  display: flex;
  flex: none;
  font-size: 22px;
  font-weight: 600;
  height: 44px;
  justify-content: center;
  width: 44px;
}
@media (prefers-color-scheme: dark) {
  .mark { color: #1b1c22; }
}
h1 {
  font-size: 22px;
  font-weight: 500;
  line-height: 28px;
  margin: 0;
}
header p {
  color: var(--sh-muted);
  font-size: 13px;
  line-height: 20px;
  margin: 2px 0 0;
}
ul {
  display: grid;
  gap: 12px;
  grid-template-columns: minmax(0, 1fr);
  list-style: none;
  margin: 0;
  padding: 0;
}
@container (min-width: 520px) {
  ul { grid-template-columns: repeat(2, minmax(0, 1fr)); }
}
a {
  align-items: flex-start;
  background: var(--sh-card);
  border-radius: 12px;
  box-shadow: 0 0 0 1px var(--sh-border);
  color: inherit;
  display: flex;
  gap: 14px;
  height: 100%;
  box-sizing: border-box;
  padding: 14px 16px;
  text-decoration: none;
  transition: background-color 120ms ease-out;
}
a:hover { background: var(--sh-card-hover); }
a:focus-visible {
  outline: 2px solid var(--sh-accent);
  outline-offset: 2px;
}
.icon-box {
  align-items: center;
  background: var(--sh-icon-bg);
  border-radius: 10px;
  color: var(--sh-accent);
  display: flex;
  flex: none;
  height: 36px;
  justify-content: center;
  width: 36px;
}
.icon {
  fill: none;
  height: 20px;
  stroke: currentColor;
  stroke-linecap: round;
  stroke-linejoin: round;
  stroke-width: 1.8;
  width: 20px;
}
.text { min-width: 0; }
.title {
  display: block;
  font-size: 14px;
  font-weight: 500;
  line-height: 20px;
}
.description {
  color: var(--sh-muted);
  display: block;
  font-size: 12px;
  line-height: 18px;
  margin-top: 2px;
}
.external {
  color: var(--sh-muted);
  flex: none;
  height: 16px;
  margin-inline-start: auto;
  width: 16px;
}
:host(:dir(rtl)) .external { transform: scaleX(-1); }
@media (prefers-reduced-motion: reduce) {
  a { transition: none; }
}
@media (forced-colors: active) {
  a { border: 1px solid CanvasText; }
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

export class NadhrSettingsHome extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode: 'open'}).adoptedStyleSheets = [styles()];
    this.heading_ = '';
    this.subtitle_ = '';
    this.items_ = [];
  }

  connectedCallback() {
    // Properties set before the element was defined shadow the accessors.
    for (const prop of ['heading', 'subtitle', 'items']) {
      if (Object.prototype.hasOwnProperty.call(this, prop)) {
        const value = this[prop];
        delete this[prop];
        this[prop] = value;
      }
    }
    this.render_();
  }

  get heading() { return this.heading_; }
  set heading(v) { this.heading_ = v || ''; this.render_(); }
  get subtitle() { return this.subtitle_; }
  set subtitle(v) { this.subtitle_ = v || ''; this.render_(); }
  get items() { return this.items_; }
  set items(v) { this.items_ = Array.isArray(v) ? v : []; this.render_(); }

  // SettingsPlugin: the home page is not a search result.
  searchContents(query) {
    return Promise.resolve(
        {canceled: false, matchCount: 0, wasClearSearch: query === ''});
  }

  focusFirstCard() {
    this.shadowRoot.querySelector('a')?.focus();
  }

  render_() {
    if (!this.isConnected) {
      return;
    }
    const headingId = 'nadhr-settings-home-heading';
    this.shadowRoot.replaceChildren(
        h('header', null,
            h('span', {class: 'mark', 'aria-hidden': 'true'}, 'ن'),
            h('div', null,
                h('h1', {id: headingId}, this.heading_),
                this.subtitle_ ? h('p', null, this.subtitle_) : null)),
        h('nav', {'aria-labelledby': headingId},
            h('ul', null, this.items_.map((item) => h('li', null,
                h('a', {
                  href: item.path,
                  id: item.id,
                  target: item.external ? '_blank' : null,
                  rel: item.external ? 'noopener' : null,
                  onclick: (e) => this.onClick_(e, item),
                },
                    h('span', {class: 'icon-box'}, icon(item.id)),
                    h('span', {class: 'text'},
                        h('span', {class: 'title'}, item.title),
                        h('span', {class: 'description'}, item.description)),
                    item.external ?
                        svg('svg', {viewBox: '0 0 24 24', class: 'external icon',
                          'aria-hidden': 'true', focusable: 'false'},
                            svg('path', {d: 'M14 4h6v6'}), svg('path', {d: 'm20 4-9 9'}),
                            svg('path', {d: 'M18 14v5a1 1 0 0 1-1 1H5a1 1 0 0 1-1-1V7a1 1 0 0 1 1-1h5'})) :
                        null))))));
  }

  onClick_(e, item) {
    if (item.external || e.button !== 0 || e.ctrlKey || e.metaKey || e.shiftKey ||
        e.altKey) {
      return;  // New tab / window: the browser follows the link.
    }
    e.preventDefault();
    this.dispatchEvent(new CustomEvent('nadhr-settings-navigate', {
      bubbles: true, composed: true, detail: {path: item.path},
    }));
  }
}

if (!customElements.get('nadhr-settings-home')) {
  customElements.define('nadhr-settings-home', NadhrSettingsHome);
}
