// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Entry point of chrome://nadhr-newtab. Message names match NadhrNewTabHandler.

import {sendWithPromise} from 'chrome://resources/js/cr.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import '/strings.m.js';

import {NewTab} from './app.js';

const proxy = {
  getNewTabState: () => sendWithPromise('getNewTabState'),
  navigate: (text) => chrome.send('newTabNavigate', [text]),
};

const strings = new Proxy({}, {get: (_, key) => loadTimeData.getString(String(key))});

new NewTab(document.getElementById('app'), proxy, strings).start();
