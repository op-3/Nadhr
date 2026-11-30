// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// First-run onboarding (chrome://nadhr-welcome). Pure logic and DOM: the
// browser proxy and strings are passed in, so the same code runs in the
// browser (onboarding.js) and in tests with a fake proxy.
//
// The proxy is the page handler (chrome.send) plus the reused Settings
// handlers for import and default browser; see onboarding.js.

import {h, replaceChildren} from '../shared/dom.js';
import {layoutPreview} from '../shared/layout_preview.js';

export const STEPS = [
  'welcome', 'language', 'layout', 'theme', 'search', 'privacy', 'performance',
  'import', 'defaultBrowser', 'ready',
];

// Keys the import handler requires (it reads every one).
const IMPORT_TYPES = {
  import_dialog_bookmarks: 'onboardingImportBookmarks',
  import_dialog_history: 'onboardingImportHistory',
  import_dialog_saved_passwords: 'onboardingImportPasswords',
  import_dialog_search_engine: 'onboardingImportSearchEngines',
  import_dialog_autofill_form_data: 'onboardingImportAutofill',
};

export class Onboarding {
  constructor(root, proxy, str) {
    this.root = root;
    this.proxy = proxy;
    this.str = str;  // key => localized string
    this.state = null;
    this.step = 0;
    this.importStatus = '';
    this.importProfiles = null;
    this.defaultBrowser = null;
  }

  async start() {
    this.state = await this.proxy.getOnboardingState();
    this.step = Math.min(Math.max(this.state.step || 0, 0), STEPS.length - 1);
    this.proxy.onImportStatus((status) => {
      this.importStatus = status;
      if (STEPS[this.step] === 'import') {
        this.render();
      }
    });
    this.root.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') {
        e.preventDefault();
        this.skip();
      }
    });
    await this.render();
  }

  // Navigation.

  async go(step) {
    this.step = Math.min(Math.max(step, 0), STEPS.length - 1);
    this.proxy.saveStep(this.step);
    await this.render();
    this.root.querySelector('h1')?.focus();
  }

  next() {
    return this.go(this.step + 1);
  }

  back() {
    return this.go(this.step - 1);
  }

  skip() {
    this.proxy.completeOnboarding();
  }

  finish() {
    if (this.state.relaunchNeeded) {
      this.proxy.completeOnboarding({relaunch: true});
    } else {
      this.proxy.completeOnboarding();
    }
  }

  // Rendering.

  async render() {
    const name = STEPS[this.step];
    const body = await this['render_' + name]();
    const isFirst = this.step === 0;
    const isLast = this.step === STEPS.length - 1;
    replaceChildren(this.root,
        h('ol', {class: 'nadhr-steps', 'aria-label': this.str.onboardingProgress},
            STEPS.map((_, i) => h('li', {
              class: i < this.step ? 'done' : null,
              'aria-current': i === this.step ? 'step' : null,
            }, h('span', {class: 'nadhr-visually-hidden'},
                this.str.onboardingStepOf.replace('$1', i + 1)
                    .replace('$2', STEPS.length))))),
        h('section', {class: 'step', dataset: {step: name}}, body),
        h('footer', {class: 'actions'},
            !isFirst && !isLast ?
                h('button', {class: 'nadhr-button text', onclick: () => this.skip()},
                    this.str.onboardingSkip) : null,
            h('span', {class: 'spacer'}),
            !isFirst ? h('button', {class: 'nadhr-button', onclick: () => this.back()},
                this.str.onboardingBack) : null,
            isLast ?
                h('button', {class: 'nadhr-button primary', onclick: () => this.finish()},
                    this.state.relaunchNeeded ? this.str.onboardingRelaunchAndStart :
                                                this.str.onboardingStart) :
                h('button', {class: 'nadhr-button primary', onclick: () => this.next()},
                    isFirst ? this.str.onboardingGetStarted : this.str.onboardingNext)));
  }

  heading(title, detail) {
    return [
      h('h1', {tabindex: '-1'}, title),
      detail ? h('p', {class: 'nadhr-muted lead'}, detail) : null,
    ];
  }

  // A radio group of choice cards. options: [{value, title, detail, picture}].
  choices(label, name, options, selected, onchange, disabled = false) {
    return h('fieldset', {class: 'nadhr-choices', disabled},
        h('legend', {class: 'nadhr-visually-hidden'}, label),
        options.map((o) => h('label', {class: 'nadhr-choice'},
            h('input', {type: 'radio', name, value: String(o.value),
              checked: String(o.value) === String(selected),
              onchange: () => onchange(o.value)}),
            o.picture || null,
            h('span', {class: 'title'}, o.title),
            o.detail ? h('span', {class: 'detail'}, o.detail) : null)));
  }

  managedNote(managed) {
    return managed ? h('p', {class: 'nadhr-managed'}, this.str.onboardingManaged) : null;
  }

  // Steps.

  render_welcome() {
    return [
      h('div', {class: 'brand', 'aria-hidden': 'true'}, h('span', {class: 'mark'}, 'ن')),
      ...this.heading(this.str.onboardingWelcomeTitle, this.str.tagline),
      h('p', null, this.str.onboardingWelcomeBody),
    ];
  }

  render_language() {
    const s = this.state;
    return [
      ...this.heading(this.str.onboardingLanguageTitle, this.str.onboardingLanguageDetail),
      this.choices(this.str.onboardingLanguageTitle, 'language',
          s.languages.map((l) => ({value: l.code, title: l.name})), s.language,
          (code) => {
            s.language = code;
            s.relaunchNeeded = code !== s.startupLanguage;
            this.proxy.setLanguage(code);
          }, s.languageManaged),
      this.managedNote(s.languageManaged),
    ];
  }

  render_layout() {
    const s = this.state;
    const layouts = ['Classic', 'Modern', 'Focus'];
    return [
      ...this.heading(this.str.onboardingLayoutTitle, this.str.onboardingLayoutDetail),
      this.choices(this.str.onboardingLayoutTitle, 'layout',
          layouts.map((n, i) => ({
            value: i,
            title: this.str['layout' + n],
            detail: this.str['layout' + n + 'Description'],
            picture: layoutPreview(i),
          })), s.layout,
          (value) => {
            s.layout = value;
            this.proxy.setLayout(value);
          }),
    ];
  }

  render_theme() {
    const s = this.state;
    return [
      ...this.heading(this.str.onboardingThemeTitle, this.str.onboardingThemeDetail),
      this.choices(this.str.onboardingThemeTitle, 'theme', [
        {value: 0, title: this.str.onboardingThemeSystem},
        {value: 1, title: this.str.onboardingThemeLight},
        {value: 2, title: this.str.onboardingThemeDark},
      ], s.theme, (value) => {
        s.theme = value;
        this.proxy.setTheme(value);
      }, s.themeManaged),
      this.managedNote(s.themeManaged),
    ];
  }

  render_search() {
    const s = this.state;
    return [
      ...this.heading(this.str.onboardingSearchTitle, this.str.onboardingSearchDetail),
      this.choices(this.str.onboardingSearchTitle, 'search',
          s.searchEngines.map((e) => ({value: e.id, title: e.name,
            detail: h('span', {class: 'nadhr-ltr'}, e.host)})),
          s.defaultSearchEngine, (id) => {
            s.defaultSearchEngine = id;
            this.proxy.setSearchEngine(id);
          }, s.searchManaged),
      this.managedNote(s.searchManaged),
    ];
  }

  toggleRow(title, detail, checked, managed, onchange) {
    const id = 'toggle-' + Math.random().toString(36).slice(2);
    return h('div', {class: 'nadhr-row'},
        h('div', null,
            h('label', {for: id, class: 'title'}, title),
            h('p', {class: 'nadhr-muted', id: id + '-detail'}, detail),
            this.managedNote(managed)),
        h('input', {type: 'checkbox', role: 'switch', class: 'nadhr-switch', id,
          'aria-describedby': id + '-detail', checked, disabled: managed,
          onchange: (e) => onchange(e.target.checked)}));
  }

  render_privacy() {
    const s = this.state;
    return [
      ...this.heading(this.str.onboardingPrivacyTitle, this.str.onboardingPrivacyDetail),
      h('div', {class: 'nadhr-card'},
          h('div', {class: 'nadhr-row'},
              h('div', null,
                  h('span', {class: 'title'}, this.str.onboardingContentBlocking),
                  h('p', {class: 'nadhr-muted'}, this.str.onboardingContentBlockingDetail)),
              h('span', {class: 'status'}, s.contentBlockingEnabled ?
                  this.str.onboardingOn : this.str.onboardingOff)),
          this.toggleRow(this.str.onboardingThreatProtection,
              this.str.onboardingThreatProtectionDetail, s.threatProtection,
              s.threatProtectionManaged, (on) => {
                s.threatProtection = on;
                this.proxy.setThreatProtection(on);
              }),
          this.toggleRow(this.str.onboardingThirdPartyCookies,
              this.str.onboardingThirdPartyCookiesDetail, s.blockThirdPartyCookies,
              s.cookiesManaged, (on) => {
                s.blockThirdPartyCookies = on;
                this.proxy.setBlockThirdPartyCookies(on);
              })),
      h('p', {class: 'nadhr-muted'}, this.str.onboardingPrivacyFootnote),
    ];
  }

  render_performance() {
    const s = this.state;
    const modes = [
      ['Adaptive', 0], ['UltraLightweight', 1], ['Balanced', 2], ['Performance', 3],
    ];
    return [
      ...this.heading(this.str.onboardingPerformanceTitle, this.str.onboardingPerformanceDetail),
      this.choices(this.str.onboardingPerformanceTitle, 'performance',
          modes.map(([n, v]) => ({
            value: v,
            title: this.str['performanceMode' + n],
            detail: this.str['performanceMode' + n + 'Description'],
          })), s.performanceMode, (value) => {
            s.performanceMode = value;
            this.proxy.setPerformanceMode(value);
          }, s.performanceManaged),
      this.managedNote(s.performanceManaged),
    ];
  }

  async render_import() {
    if (this.importProfiles === null) {
      this.importProfiles = await this.proxy.getImportProfiles();
    }
    const profiles = this.importProfiles;
    const heading = this.heading(this.str.onboardingImportTitle, this.str.onboardingImportDetail);
    if (!profiles.length) {
      return [...heading, h('p', {class: 'nadhr-muted'}, this.str.onboardingImportNone)];
    }
    this.importIndex ??= profiles[0].index;
    const selected = profiles.find((p) => p.index === this.importIndex) || profiles[0];
    this.importTypes ??= Object.fromEntries(Object.keys(IMPORT_TYPES).map((k) => [k, true]));
    const supported = {
      import_dialog_bookmarks: selected.favorites,
      import_dialog_history: selected.history,
      import_dialog_saved_passwords: selected.passwords,
      import_dialog_search_engine: selected.search,
      import_dialog_autofill_form_data: selected.autofillFormData,
    };
    const busy = this.importStatus === 'inProgress';
    return [
      ...heading,
      h('label', {class: 'title', for: 'import-source'}, this.str.onboardingImportFrom),
      h('select', {class: 'nadhr-field', id: 'import-source', disabled: busy,
        onchange: (e) => {
          this.importIndex = Number(e.target.value);
          this.render();
        }}, profiles.map((p) => h('option', {value: p.index,
          selected: p.index === selected.index}, p.name))),
      h('fieldset', {class: 'import-types', disabled: busy},
          h('legend', {class: 'nadhr-visually-hidden'}, this.str.onboardingImportTitle),
          Object.entries(IMPORT_TYPES).filter(([k]) => supported[k]).map(([k, key]) =>
            h('label', {class: 'check'},
                h('input', {type: 'checkbox', checked: this.importTypes[k],
                  onchange: (e) => {
                    this.importTypes[k] = e.target.checked;
                  }}),
                this.str[key]))),
      h('div', {class: 'row-actions'},
          h('button', {class: 'nadhr-button', disabled: busy,
            onclick: () => {
              // Unsupported or unticked types are sent as false; every key is sent.
              const types = Object.fromEntries(Object.keys(IMPORT_TYPES).map(
                  (k) => [k, Boolean(supported[k] && this.importTypes[k])]));
              this.proxy.importData(selected.index, types);
            }}, this.str.onboardingImportButton),
          h('span', {role: 'status', class: 'nadhr-muted'}, {
            inProgress: this.str.onboardingImportInProgress,
            succeeded: this.str.onboardingImportSucceeded,
            failed: this.str.onboardingImportFailed,
          }[this.importStatus] || '')),
    ];
  }

  async render_defaultBrowser() {
    this.defaultBrowser = await this.proxy.getDefaultBrowserState();
    const d = this.defaultBrowser;
    const heading = this.heading(this.str.onboardingDefaultTitle, this.str.onboardingDefaultDetail);
    if (d.isDisabledByPolicy) {
      return [...heading, this.managedNote(true)];
    }
    if (d.isDefault) {
      return [...heading, h('p', {role: 'status'}, this.str.onboardingDefaultAlready)];
    }
    if (!d.canBeDefault) {
      return [...heading, h('p', {class: 'nadhr-muted'}, this.str.onboardingDefaultUnavailable)];
    }
    return [
      ...heading,
      h('div', {class: 'row-actions'},
          h('button', {class: 'nadhr-button',
            onclick: async () => {
              this.proxy.setAsDefaultBrowser(false);
              // The operating system may show its own settings; re-check on return.
              window.addEventListener('focus', () => this.render(), {once: true});
            }}, this.str.onboardingDefaultButton)),
    ];
  }

  render_ready() {
    return [
      ...this.heading(this.str.onboardingReadyTitle, this.str.onboardingReadyDetail),
      this.state.relaunchNeeded ?
          h('p', {role: 'status'}, this.str.onboardingRelaunchNote) : null,
      h('p', {class: 'nadhr-muted'}, this.str.onboardingReadySettingsNote),
    ];
  }
}
