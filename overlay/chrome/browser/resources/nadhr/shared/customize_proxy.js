// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Browser side of <nadhr-customize-panel>: message names of
// nadhr::CustomizeHandler (chrome/browser/ui/webui/nadhr). Used by Settings
// and the New Tab page; tests pass a fake with the same shape.

import {addWebUiListener, sendWithPromise} from 'chrome://resources/js/cr.js';

export const customizeProxy = {
  getState: () => sendWithPromise('getCustomizeState'),
  onStateChanged: (callback) => addWebUiListener('customize-state-changed', callback),
  setColorScheme: (scheme) => chrome.send('customizeSetColorScheme', [scheme]),
  applyTheme: (selection, seed, variant, grayscale) =>
      chrome.send('customizeApplyTheme', [selection, seed, variant, grayscale]),
  saveCustomTheme: (theme) => sendWithPromise('customizeSaveCustomTheme', theme),
  deleteCustomTheme: (id) => chrome.send('customizeDeleteCustomTheme', [id]),
  setFollowDeviceColors: (on) => chrome.send('customizeSetFollowDeviceColors', [on]),
  setLayout: (layout) => chrome.send('customizeSetLayout', [layout]),
  setLayoutOption: (layout, key, value) =>
      chrome.send('customizeSetLayoutOption', [layout, key, value]),
  resetLayout: (layout) => chrome.send('customizeResetLayout', [layout]),
  setToolbarItem: (id, shown) => chrome.send('customizeSetToolbarItem', [id, shown]),
  setShortcutsVisible: (on) => chrome.send('customizeSetShortcutsVisible', [on]),
  setShortcutsMode: (mode) => chrome.send('customizeSetShortcutsMode', [mode]),
  setShortcuts: (list) => chrome.send('customizeSetShortcuts', [list]),
  resetAll: () => chrome.send('customizeResetAll'),
  setAutoPip: (on) => chrome.send('customizeSetAutoPip', [on]),
};
