// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Entry point of chrome://nadhr-welcome: connects the onboarding to the
// browser. Message names match NadhrOnboardingHandler and the reused Settings
// handlers (ImportDataHandler, DefaultBrowserHandler).

import {addWebUiListener, sendWithPromise} from 'chrome://resources/js/cr.js';
import {loadTimeData} from 'chrome://resources/js/load_time_data.js';
import '/strings.m.js';

import {Onboarding} from './app.js';

const proxy = {
  getOnboardingState: () => sendWithPromise('getOnboardingState'),
  saveStep: (step) => chrome.send('saveOnboardingStep', [step]),
  setLanguage: (code) => chrome.send('setOnboardingLanguage', [code]),
  setLayout: (layout) => chrome.send('setOnboardingLayout', [layout]),
  setTheme: (theme) => chrome.send('setOnboardingTheme', [theme]),
  setSearchEngine: (id) => chrome.send('setOnboardingSearchEngine', [id]),
  setThreatProtection: (on) => chrome.send('setOnboardingThreatProtection', [on]),
  setBlockThirdPartyCookies: (on) => chrome.send('setOnboardingBlockThirdPartyCookies', [on]),
  setPerformanceMode: (mode) => chrome.send('setOnboardingPerformanceMode', [mode]),
  completeOnboarding: (options) =>
    chrome.send('completeOnboarding', [Boolean(options && options.relaunch)]),
  getImportProfiles: () => sendWithPromise('initializeImportDialog'),
  importData: (index, types) => chrome.send('importData', [index, types]),
  onImportStatus: (callback) => addWebUiListener('import-data-status-changed', callback),
  getDefaultBrowserState: () => sendWithPromise('requestDefaultBrowserState'),
  setAsDefaultBrowser: (pin) => chrome.send('setAsDefaultBrowser', [pin]),
};

const strings = new Proxy({}, {get: (_, key) => loadTimeData.getString(String(key))});

new Onboarding(document.getElementById('app'), proxy, strings).start();
