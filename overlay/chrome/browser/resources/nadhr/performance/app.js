// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Performance Center (chrome://nadhr-performance). Pure logic and DOM; the
// browser proxy and strings are passed in (see performance.js).

import {h, replaceChildren} from '../shared/dom.js';

const MODES = [
  ['Adaptive', 0], ['UltraLightweight', 1], ['Balanced', 2], ['Performance', 3],
];

export class PerformanceCenter {
  constructor(root, proxy, str, lang) {
    this.root = root;
    this.proxy = proxy;
    this.str = str;
    this.state = null;
    this.tasks = [];
    const locale = lang || document.documentElement.lang || undefined;
    this.mb = new Intl.NumberFormat(locale, {style: 'unit', unit: 'megabyte',
      maximumFractionDigits: 0});
    this.gb = new Intl.NumberFormat(locale, {style: 'unit', unit: 'gigabyte',
      maximumFractionDigits: 1});
    this.pct = new Intl.NumberFormat(locale, {style: 'percent', maximumFractionDigits: 0});
    this.cpu = new Intl.NumberFormat(locale, {maximumFractionDigits: 1});
  }

  async start() {
    this.state = await this.proxy.getPerformanceState();
    this.proxy.onTasks((tasks, state) => {
      this.tasks = tasks;
      this.state = state;
      this.render();
    });
    this.render();
  }

  render() {
    const s = this.state;
    const used = s.totalMemory > 0 ? (s.totalMemory - s.availableMemory) / s.totalMemory : 0;
    replaceChildren(this.root,
        h('header', null,
            h('h1', null, this.str.performanceTitle),
            h('p', {class: 'nadhr-muted'}, this.str.performanceDetail)),
        h('section', {class: 'summary', 'aria-label': this.str.performanceSummary},
            this.stat(this.str.performanceMemoryInUse, this.pct.format(used),
                this.str.performanceMemoryOf.replace('$1', this.gb.format(s.totalMemory / 2 ** 30))),
            this.stat(this.str.performanceSleepingTabs, String(s.sleepingTabs),
                this.str.performanceOpenTabs.replace('$1', String(s.openTabs)))),
        h('section', null,
            h('h2', null, this.str.performanceModeHeading),
            h('fieldset', {class: 'nadhr-choices', disabled: s.modeManaged},
                h('legend', {class: 'nadhr-visually-hidden'}, this.str.performanceModeHeading),
                MODES.map(([name, value]) => h('label', {class: 'nadhr-choice'},
                    h('input', {type: 'radio', name: 'mode', value: String(value),
                      checked: value === s.mode,
                      onchange: () => {
                        s.mode = value;
                        this.proxy.setMode(value);
                      }}),
                    h('span', {class: 'title'}, this.str['performanceMode' + name]),
                    h('span', {class: 'detail'}, this.str['performanceMode' + name + 'Description'])))),
            s.modeManaged ? h('p', {class: 'nadhr-managed'}, this.str.performanceManaged) : null),
        h('section', null,
            h('h2', null, this.str.performanceUsageHeading),
            this.tasks.length ? this.table() :
                h('p', {class: 'nadhr-muted', role: 'status'}, this.str.performanceMeasuring)));
  }

  stat(label, value, detail) {
    return h('div', {class: 'nadhr-card stat'},
        h('span', {class: 'nadhr-muted'}, label),
        h('span', {class: 'value'}, value),
        h('span', {class: 'nadhr-muted'}, detail));
  }

  table() {
    const types = {
      tab: this.str.performanceTypeTab, extension: this.str.performanceTypeExtension,
      browser: this.str.performanceTypeBrowser, gpu: this.str.performanceTypeGpu,
      utility: this.str.performanceTypeUtility, other: this.str.performanceTypeOther,
    };
    return h('table', {class: 'usage'},
        h('thead', null, h('tr', null,
            h('th', {scope: 'col'}, this.str.performanceColumnName),
            h('th', {scope: 'col'}, this.str.performanceColumnType),
            h('th', {scope: 'col', class: 'num'}, this.str.performanceColumnMemory),
            h('th', {scope: 'col', class: 'num'}, this.str.performanceColumnCpu))),
        h('tbody', null, this.tasks.map((t) => h('tr', null,
            // Titles may be in any language: each takes its own direction.
            h('td', {class: 'name', dir: 'auto'}, t.title),
            h('td', null, types[t.type] || types.other),
            h('td', {class: 'num'}, this.mb.format(t.memory / 2 ** 20)),
            h('td', {class: 'num'}, this.cpu.format(t.cpu))))));
  }
}
