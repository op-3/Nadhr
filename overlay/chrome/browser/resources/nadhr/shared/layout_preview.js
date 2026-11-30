// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Small wireframe pictures of the three browser layouts (values of
// nadhr::Layout). Drawn with currentColor and the accent so they follow the
// theme; mirrored by CSS in right-to-left languages, like the real browser.

import {svg} from './dom.js';

const W = 160;
const H = 96;

function frame(...children) {
  return svg('svg', {
    viewBox: `0 0 ${W} ${H}`,
    class: 'nadhr-layout-preview',
    'aria-hidden': 'true',
    focusable: 'false',
  },
      svg('rect', {x: 0.5, y: 0.5, width: W - 1, height: H - 1, rx: 6,
        fill: 'var(--nadhr-surface-raised)', stroke: 'var(--nadhr-border)'}),
      ...children);
}

function bar(x, y, w, h, accent = false) {
  return svg('rect', {x, y, width: w, height: h, rx: 2,
    fill: accent ? 'var(--nadhr-accent)' : 'currentColor',
    opacity: accent ? 1 : 0.18});
}

function page(x, y) {
  return svg('rect', {x, y, width: W - x - 6, height: H - y - 6, rx: 3,
    fill: 'currentColor', opacity: 0.06});
}

const PREVIEWS = [
  // Classic: tabs on top, toolbar, bookmarks bar.
  () => frame(bar(6, 6, 34, 8, true), bar(42, 6, 34, 8), bar(78, 6, 34, 8),
      bar(6, 18, 148, 9), bar(6, 30, 148, 5), page(6, 40)),
  // Modern: vertical tab sidebar, compact toolbar.
  () => frame(bar(6, 6, 34, 6, true), bar(6, 15, 34, 6), bar(6, 24, 34, 6),
      bar(6, 33, 34, 6), bar(44, 6, 110, 9), page(44, 19)),
  // Focus: narrow tab rail, minimal toolbar.
  () => frame(bar(6, 6, 8, 8, true), bar(6, 17, 8, 8), bar(6, 28, 8, 8),
      bar(18, 6, 136, 6), page(18, 15)),
];

export function layoutPreview(layout) {
  return (PREVIEWS[layout] || PREVIEWS[1])();
}
