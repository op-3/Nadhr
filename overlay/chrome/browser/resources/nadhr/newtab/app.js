// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Nadhr New Tab page (chrome://nadhr-newtab). Pure logic and DOM; the
// browser proxy and strings are passed in (see newtab.js).
//
// Shortcuts follow Customize Nadhr > New Tab: hidden, most visited (local
// history) or the user's own list. The Customize Nadhr panel is loaded only
// when its button is first used.

import {h, replaceChildren} from '../shared/dom.js';

const MAX_TILES = 12;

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
    this.tiles = null;  // container replaced on updates; the search box stays
    this.panel = null;
  }

  async start() {
    this.state = await this.proxy.getNewTabState();
    this.render();
    if (this.proxy.onCustomizeChanged) {
      // Settings changed here or elsewhere (another window, Settings): update
      // the shortcuts and the theme colors without reloading the page.
      this.proxy.onCustomizeChanged(() => this.refresh());
    }
  }

  async refresh() {
    this.state = await this.proxy.getNewTabState();
    this.tiles.replaceWith(this.renderTiles());
    const colors = document.querySelector('link[href^="chrome://theme/colors.css"]');
    if (colors) {
      const url = new URL(colors.href);
      url.searchParams.set('v', String(Date.now()));
      colors.href = url.href;
    }
  }

  renderTiles() {
    const s = this.state;
    const tiles = (s.tiles || []).slice(0, MAX_TILES);
    this.tiles = s.shortcutsVisible === false ? h('div', {class: 'tiles', hidden: true}) :
        h('nav', {class: 'tiles', 'aria-label': this.str.newtabShortcuts},
            tiles.length ?
                h('ul', null, tiles.map((t) => h('li', null,
                    h('a', {href: t.url, class: 'tile', title: t.url},
                        h('img', {src: faviconUrl(t.url), alt: '', width: 24, height: 24}),
                        // Titles may be in any language: each takes its own direction.
                        h('span', {class: 'tile-title', dir: 'auto'}, t.title || t.url))))) :
                h('p', {class: 'nadhr-muted empty'}, this.str.newtabNoShortcuts));
    return this.tiles;
  }

  async openCustomize() {
    if (!this.panel) {
      await import('../shared/customize_panel.js');
      this.panel = document.createElement('nadhr-customize-panel');
      this.panel.proxy = this.proxy.customize;
      document.body.append(this.panel);
    }
    await this.panel.open();
  }

  render() {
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
        this.renderTiles(),
        h('footer', null,
            this.proxy.customize ?
                h('button', {type: 'button', class: 'nadhr-button text customize',
                  onclick: () => this.openCustomize()}, this.str.newtabCustomize) :
                h('a', {href: 'chrome://settings/appearance', class: 'nadhr-button text'},
                    this.str.newtabCustomize)));
  }
}
