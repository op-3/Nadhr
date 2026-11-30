// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Entry point of chrome://nadhr-performance. Message names match
// NadhrPerformanceHandler.

import {addWebUiListener, sendWithPromise} from 'chrome://resources/js/cr.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import '/strings.m.js';

import {PerformanceCenter} from './app.js';

const proxy = {
  getPerformanceState: () => sendWithPromise('getPerformanceState'),
  setMode: (mode) => chrome.send('setPerformanceMode', [mode]),
  onTasks: (callback) => addWebUiListener('performance-tasks', callback),
};

const strings = new Proxy({}, {get: (_, key) => loadTimeData.getString(String(key))});

new PerformanceCenter(document.getElementById('app'), proxy, strings).start();
