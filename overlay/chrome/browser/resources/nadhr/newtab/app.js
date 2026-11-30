// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Nadhr New Tab page (chrome://nadhr-newtab). Pure logic and DOM; the
// browser proxy and strings are passed in (see newtab.js).

import {h, replaceChildren} from '../shared/dom.js';

const MAX_TILES = 8;

export function faviconUrl(pageUrl) {
  return 'chrome://favicon2/?size=24&scaleFactor=2x&showFallbackMonogram=&pageUrl=' +
      encodeURIComponent(pageUrl);
}

export class NewTab {
  constructor(root, proxy, str) {
    this.root = root;
    this.proxy = proxy;
    this.str = str;
    this.state = null;
  }

  async start() {
    this.state = await this.proxy.getNewTabState();
    this.render();
  }

  render() {
    const tiles = (this.state.tiles || []).slice(0, MAX_TILES);
    replaceChildren(this.root,
        h('div', {class: 'brand', 'aria-hidden': 'true'}, h('span', {class: 'mark'}, 'ن')),
        h('form', {class: 'search', role: 'search',
          onsubmit: (e) => {
            e.preventDefault();
            const text = e.target.elements.q.value.trim();
            if (text) {
              this.proxy.navigate(text);
            }
          }},
            h('label', {class: 'nadhr-visually-hidden', for: 'q'}, this.str.newtabSearchLabel),
            h('input', {id: 'q', name: 'q', class: 'nadhr-field', type: 'search',
              autocomplete: 'off', spellcheck: 'false', autofocus: true,
              placeholder: this.str.newtabSearchLabel})),
        h('nav', {class: 'tiles', 'aria-label': this.str.newtabShortcuts},
            tiles.length ?
                h('ul', null, tiles.map((t) => h('li', null,
                    h('a', {href: t.url, class: 'tile', title: t.url},
                        h('img', {src: faviconUrl(t.url), alt: '', width: 24, height: 24}),
                        // Titles may be in any language: each takes its own direction.
                        h('span', {class: 'tile-title', dir: 'auto'}, t.title || t.url))))) :
                h('p', {class: 'nadhr-muted empty'}, this.str.newtabNoShortcuts)),
        h('footer', null,
            h('a', {href: 'chrome://settings/appearance', class: 'nadhr-button text'},
                this.str.newtabCustomize)));
  }
}
