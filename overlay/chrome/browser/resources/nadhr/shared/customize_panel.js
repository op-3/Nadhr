// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// <nadhr-customize-panel>: the Customize Nadhr side sheet, opened from
// Settings > Appearance and the New Tab page. Sections: Appearance and themes,
// Browser layout, Customize layout, Toolbar, New Tab and shortcuts, plus
// Reset to default.
//
// A modal <dialog> anchored to the inline end (right, or left in Arabic):
// the browser gives it focus containment, Escape and an inert page behind.
// Nothing is built or fetched until it first opens. Every control writes an
// existing browser setting through `proxy` (customize_proxy.js /
// nadhr::CustomizeHandler); the handler pushes the new state back, so two
// open panels and the New Tab page stay in sync.
//
// Plain DOM (Trusted Types: no innerHTML). Styles in a constructed sheet.

import {h, svg} from './dom.js';
import './layout_picker.js';
import {PRESETS, Variant, isHexColor, onColor, swatchColors} from './themes.js';

// nadhr::Layout values.
const Layout = {CLASSIC: 0, VERTICAL: 1, FOCUS: 2, DYNAMIC: 3, COMPACT: 4};

// Option defaults of each layout (LayoutController::DefaultSpecFor).
const LAYOUT_DEFAULTS = {
  [Layout.CLASSIC]: {density: 'comfortable', bookmarks: 'always', home: true, forward: true},
  [Layout.DYNAMIC]: {density: 'comfortable', bookmarks: 'ntp', home: false, forward: true},
  [Layout.COMPACT]: {density: 'compact', bookmarks: 'hidden', home: false, forward: true},
  [Layout.VERTICAL]: {width: 'normal', auto_collapse: false},
  [Layout.FOCUS]: {auto_hide: true, reveal_on_hover: true},
};

// Toolbar buttons the user may show or hide (string key of the label).
const TOOLBAR_ITEMS = [
  ['home', 'customizeHome'], ['forward', 'customizeForward'],
  ['downloads', 'customizeTbDownloads'], ['bookmarks', 'customizeTbBookmarks'],
  ['readingList', 'customizeTbReadingList'], ['tabSearch', 'customizeTbTabSearch'],
  ['splitView', 'customizeTbSplit'], ['taskManager', 'customizeTbTaskManager'],
  ['print', 'customizeTbPrint'], ['copyLink', 'customizeTbCopyLink'],
];

const MAX_SHORTCUTS = 12;
const ColorScheme = {DEVICE: 0, LIGHT: 1, DARK: 2};

const STYLES = `
:host {
  --cp-accent: var(--color-sys-primary, #5560d4);
  --cp-on-accent: var(--color-sys-on-primary, #ffffff);
  --cp-surface: var(--color-sys-surface, #ffffff);
  --cp-sunken: var(--color-sys-surface-container, #f2f3f6);
  --cp-text: var(--color-sys-on-surface, #1f1f1f);
  --cp-muted: var(--color-sys-on-surface-subtle, #5f6368);
  --cp-border: var(--color-sys-divider, #dadce0);
  --cp-danger: var(--color-sys-error, #b3261e);
  --cp-scrim: rgb(0 0 0 / 0.32);
}
@media (prefers-color-scheme: dark) {
  :host {
    --cp-accent: var(--color-sys-primary, #a9b2ff);
    --cp-on-accent: var(--color-sys-on-primary, #1a1d5c);
    --cp-surface: var(--color-sys-surface, #202124);
    --cp-sunken: var(--color-sys-surface-container, #2a2b2f);
    --cp-text: var(--color-sys-on-surface, #e3e3e3);
    --cp-muted: var(--color-sys-on-surface-subtle, #bdc1c6);
    --cp-border: var(--color-sys-divider, #3c3f44);
    --cp-danger: var(--color-sys-error, #f2b8b5);
  }
}
dialog {
  background: var(--cp-surface);
  border: 0;
  box-shadow: 0 0 0 1px var(--cp-border), 0 8px 28px rgb(0 0 0 / 0.18);
  box-sizing: border-box;
  color: var(--cp-text);
  font: 13px/20px system-ui, sans-serif;
  height: 100%;
  inset-block: 0;
  inset-inline: auto 0;
  margin: 0;
  max-height: 100%;
  max-width: 100vw;
  padding: 0;
  position: fixed;
  width: 400px;
}
dialog[open] {
  animation: slide-in 160ms ease-out;
  display: flex;
  flex-direction: column;
}
dialog::backdrop { background: var(--cp-scrim); }
@keyframes slide-in {
  from { opacity: 0; transform: translateX(16px); }
}
:host(:dir(rtl)) dialog[open] { animation-name: slide-in-rtl; }
@keyframes slide-in-rtl {
  from { opacity: 0; transform: translateX(-16px); }
}
header {
  align-items: center;
  border-bottom: 1px solid var(--cp-border);
  display: flex;
  gap: 8px;
  padding: 14px 12px 14px 20px;
}
:host(:dir(rtl)) header { padding: 14px 20px 14px 12px; }
h2 { flex: 1; font-size: 16px; font-weight: 600; line-height: 24px; margin: 0; }
.body { flex: 1; overflow-y: auto; padding: 4px 0 16px; }
footer {
  border-top: 1px solid var(--cp-border);
  display: flex;
  flex-wrap: wrap;
  gap: 8px;
  justify-content: flex-end;
  padding: 12px 20px;
}
details { border-bottom: 1px solid var(--cp-border); }
summary {
  align-items: center;
  cursor: pointer;
  display: flex;
  font-size: 14px;
  font-weight: 600;
  gap: 8px;
  list-style: none;
  padding: 14px 20px;
}
summary::-webkit-details-marker { display: none; }
summary::after {
  /* Physical borders: the chevron points down (open: up) in both directions. */
  border-bottom: 2px solid currentColor;
  border-right: 2px solid currentColor;
  content: '';
  height: 6px;
  margin-inline-start: auto;
  opacity: 0.6;
  transform: rotate(45deg);
  width: 6px;
}
details[open] > summary::after { transform: rotate(-135deg); }
summary:focus-visible, button:focus-visible, input:focus-visible + *, a:focus-visible,
input[type=text]:focus-visible, input[type=url]:focus-visible {
  outline: 2px solid var(--cp-accent);
  outline-offset: 2px;
}
.section { display: flex; flex-direction: column; gap: 16px; padding: 0 20px 18px; }
.label { color: var(--cp-muted); font-size: 12px; font-weight: 500; margin: 0 0 8px; }
.note { color: var(--cp-muted); font-size: 12px; line-height: 18px; margin: 0; }
.managed { align-items: center; color: var(--cp-muted); display: flex; font-size: 12px; gap: 6px; margin: 0; }
.managed svg { fill: none; flex: none; height: 14px; stroke: currentColor; stroke-width: 1.8; width: 14px; }
.error { color: var(--cp-danger); font-size: 12px; margin: 4px 0 0; }
fieldset { border: 0; margin: 0; min-width: 0; padding: 0; }
legend { padding: 0; }
.vh, input.vh {
  clip-path: inset(50%); height: 1px; margin: 0; overflow: hidden; position: absolute;
  white-space: nowrap; width: 1px;
}
/* Segmented control (radio group). */
.segmented {
  background: var(--cp-sunken);
  border-radius: 10px;
  display: grid;
  gap: 2px;
  grid-auto-columns: minmax(0, 1fr);
  grid-auto-flow: column;
  padding: 3px;
}
.segmented label { cursor: pointer; display: block; position: relative; }
.segmented span {
  border-radius: 8px;
  display: block;
  font-weight: 500;
  min-height: 32px;
  overflow: hidden;
  padding: 6px 8px;
  text-align: center;
  text-overflow: ellipsis;
  white-space: nowrap;
  box-sizing: border-box;
}
.segmented input:checked + span {
  background: var(--cp-surface);
  box-shadow: 0 1px 2px rgb(0 0 0 / 0.2);
  color: var(--cp-accent);
}
.segmented input:focus-visible + span { outline: 2px solid var(--cp-accent); outline-offset: -2px; }
fieldset:disabled label { cursor: default; opacity: 0.6; }
/* Color swatches. */
.swatches {
  display: grid;
  gap: 10px;
  grid-template-columns: repeat(auto-fill, minmax(36px, 1fr));
  justify-items: center;
}
.swatch { cursor: pointer; display: block; position: relative; }
.chip, .add {
  border-radius: 50%;
  box-sizing: border-box;
  display: block;
  height: 36px;
  width: 36px;
}
.chip {
  background: conic-gradient(var(--c1) 0 50%, var(--c2) 50% 75%, var(--c3) 75% 100%);
  box-shadow: inset 0 0 0 1px rgb(0 0 0 / 0.12);
}
.swatch input:checked + .chip {
  box-shadow: 0 0 0 2px var(--cp-surface), 0 0 0 4px var(--cp-accent);
}
.swatch input:focus-visible + .chip { outline: 2px solid var(--cp-accent); outline-offset: 5px; }
.add {
  align-items: center;
  background: transparent;
  border: 1.5px dashed var(--cp-muted);
  color: var(--cp-muted);
  cursor: pointer;
  display: flex;
  justify-content: center;
  padding: 0;
}
.add:hover { border-color: var(--cp-accent); color: var(--cp-accent); }
.add svg { height: 16px; stroke: currentColor; stroke-width: 2; width: 16px; }
/* Rows with a switch. */
.row { align-items: center; display: flex; gap: 12px; justify-content: space-between; }
.row .text { min-width: 0; }
.row .title { display: block; }
.switch {
  appearance: none;
  background: var(--cp-border);
  border-radius: 10px;
  cursor: pointer;
  flex: none;
  height: 20px;
  margin: 0;
  position: relative;
  transition: background-color 120ms;
  width: 36px;
}
.switch::before {
  background: #ffffff;
  border-radius: 50%;
  box-shadow: 0 1px 2px rgb(0 0 0 / 0.3);
  content: '';
  height: 16px;
  inset-block-start: 2px;
  inset-inline-start: 2px;
  position: absolute;
  transition: inset-inline-start 120ms;
  width: 16px;
}
.switch:checked { background: var(--cp-accent); }
.switch:checked::before { inset-inline-start: 18px; }
.switch:disabled { cursor: default; opacity: 0.5; }
.switch:focus-visible { outline: 2px solid var(--cp-accent); outline-offset: 2px; }
/* Buttons and fields. */
button.text, button.filled, button.outline {
  border-radius: 16px;
  cursor: pointer;
  font: inherit;
  font-weight: 500;
  min-height: 32px;
  padding: 5px 16px;
}
button.text { background: transparent; border: 0; color: var(--cp-accent); }
button.text:hover { background: var(--cp-sunken); }
button.filled { background: var(--cp-accent); border: 0; color: var(--cp-on-accent); }
button.outline { background: transparent; border: 1px solid var(--cp-border); color: var(--cp-accent); }
button.danger { color: var(--cp-danger); }
button:disabled { cursor: default; opacity: 0.5; }
.icon-button {
  align-items: center;
  background: transparent;
  border: 0;
  border-radius: 50%;
  color: var(--cp-muted);
  cursor: pointer;
  display: inline-flex;
  height: 32px;
  justify-content: center;
  padding: 0;
  width: 32px;
}
.icon-button:hover { background: var(--cp-sunken); color: var(--cp-text); }
.icon-button:disabled { opacity: 0.35; cursor: default; }
.icon-button svg { fill: none; height: 18px; stroke: currentColor; stroke-linecap: round;
  stroke-linejoin: round; stroke-width: 1.8; width: 18px; }
.field { display: flex; flex-direction: column; gap: 4px; }
.field input[type=text], .field input[type=url] {
  background: var(--cp-sunken);
  border: 1px solid transparent;
  border-radius: 8px;
  color: inherit;
  font: inherit;
  min-height: 32px;
  padding: 5px 10px;
  box-sizing: border-box;
}
.field input[aria-invalid=true] { border-color: var(--cp-danger); }
.color-field { align-items: center; display: flex; gap: 8px; }
.color-field input[type=color] {
  background: none;
  border: 1px solid var(--cp-border);
  border-radius: 8px;
  cursor: pointer;
  height: 32px;
  padding: 2px;
  width: 44px;
}
.color-field input[type=text] { flex: 1; font-family: ui-monospace, monospace; }
.editor {
  background: var(--cp-sunken);
  border-radius: 12px;
  display: flex;
  flex-direction: column;
  gap: 12px;
  padding: 14px;
}
.editor .actions, .theme-actions { display: flex; gap: 8px; justify-content: flex-end; }
.preview {
  border: 1px solid var(--cp-border);
  border-radius: 10px;
  overflow: hidden;
}
.preview .bar { align-items: center; display: flex; gap: 6px; padding: 6px 10px; }
.preview .tab { border-radius: 6px; font-size: 11px; padding: 2px 10px; }
.preview .page { display: flex; gap: 8px; padding: 12px 10px; }
.preview .button { border-radius: 12px; font-size: 11px; padding: 3px 10px; }
/* Shortcut list. */
.shortcuts { display: flex; flex-direction: column; gap: 2px; list-style: none; margin: 0; padding: 0; }
.shortcuts li { align-items: center; display: flex; gap: 4px; min-height: 40px; }
.shortcuts .text { flex: 1; min-width: 0; }
.shortcuts .title, .shortcuts .url {
  display: block; overflow: hidden; text-overflow: ellipsis; white-space: nowrap;
}
.shortcuts .url { color: var(--cp-muted); font-size: 12px; }
.choice-cards { display: grid; gap: 8px; }
.choice-cards label {
  border: 1px solid var(--cp-border);
  border-radius: 10px;
  cursor: pointer;
  display: flex;
  gap: 10px;
  padding: 10px 12px;
}
.choice-cards label:has(input:checked) { border-color: var(--cp-accent); }
.choice-cards input { accent-color: var(--cp-accent); margin: 3px 0 0; }
.choice-cards input:focus-visible { outline: 2px solid var(--cp-accent); outline-offset: 2px; }
.choice-cards .detail { color: var(--cp-muted); display: block; font-size: 12px; }
@media (prefers-reduced-motion: reduce) {
  dialog[open] { animation: none; }
  .switch, .switch::before { transition: none; }
}
@media (forced-colors: active) {
  .swatch input:checked + .chip { outline: 3px solid Highlight; outline-offset: 2px; }
  .segmented input:checked + span { outline: 2px solid Highlight; }
}
`;

let sheet = null;

function styles() {
  if (!sheet) {
    sheet = new CSSStyleSheet();
    sheet.replaceSync(STYLES);
  }
  return sheet;
}

function icon(...paths) {
  return svg('svg', {viewBox: '0 0 24 24', 'aria-hidden': 'true', focusable: 'false'},
      paths.map((d) => svg('path', {d})));
}

const ICONS = {
  close: ['M6 6l12 12', 'M18 6L6 18'],
  plus: ['M12 5v14', 'M5 12h14'],
  up: ['M12 19V5', 'M6 11l6-6 6 6'],
  down: ['M12 5v14', 'M6 13l6 6 6-6'],
  remove: ['M5 7h14', 'M10 11v6', 'M14 11v6', 'M7 7l1 12h8l1-12', 'M9 7V4h6v3'],
  lock: ['M7 11V8a5 5 0 0 1 10 0v3', 'M5 11h14v9H5z'],
};

export class NadhrCustomizePanel extends HTMLElement {
  constructor() {
    super();
    this.attachShadow({mode: 'open'}).adoptedStyleSheets = [styles()];
    this.proxy = null;
    this.state = null;
    this.dialog_ = null;
    this.body_ = null;
    this.opener_ = null;
    this.listening_ = false;
    this.openSections_ = new Set(['appearance']);
    this.editor_ = null;        // custom theme being created or edited
    this.editorError_ = '';
    this.shortcutDraft_ = {url: '', title: '', error: ''};
    this.confirmReset_ = false;
  }

  connectedCallback() {
    if (Object.prototype.hasOwnProperty.call(this, 'proxy')) {
      const proxy = this.proxy;
      delete this.proxy;
      this.proxy = proxy;
    }
  }

  get str() {
    return (this.state && this.state.strings) || {};
  }

  async open() {
    this.opener_ = document.activeElement;
    this.state = await this.proxy.getState();
    if (!this.listening_) {
      this.listening_ = true;
      this.proxy.onStateChanged((state) => {
        this.state = state;
        if (this.dialog_ && this.dialog_.open) {
          this.render_();
        }
      });
    }
    if (!this.dialog_) {
      this.dialog_ = h('dialog', {
        'aria-labelledby': 'cp-title',
        onclose: () => this.onClosed_(),
        // A click on the backdrop lands on the dialog itself.
        onclick: (e) => {
          if (e.target === this.dialog_) {
            this.close();
          }
        },
      });
      this.shadowRoot.append(this.dialog_);
    }
    this.render_();
    this.dialog_.showModal();
    this.shadowRoot.querySelector('summary')?.focus();
  }

  close() {
    this.dialog_?.close();
  }

  onClosed_() {
    this.editor_ = null;
    this.confirmReset_ = false;
    if (this.opener_ && this.opener_.isConnected) {
      this.opener_.focus();
    }
  }

  // Rebuilds the content, keeping focus, scroll and open sections.
  render_() {
    const s = this.str;
    const focusKey = this.shadowRoot.activeElement?.dataset?.key;
    const scroll = this.body_ ? this.body_.scrollTop : 0;
    this.body_ = h('div', {class: 'body'},
        this.section_('appearance', s.customizeAppearance, this.appearance_()),
        this.section_('layout', s.customizeLayout, this.layout_()),
        this.section_('layoutOptions', s.customizeLayoutOptions, this.layoutOptions_()),
        this.section_('toolbar', s.customizeToolbar, this.toolbar_()),
        this.section_('newtab', s.customizeNewTab, this.newTab_()),
        this.section_('videos', s.customizeVideos, [this.toggle_('auto-pip',
            s.customizeAutoPip, !!this.state.autoPip, (on) => this.proxy.setAutoPip(on),
            {detail: s.customizeAutoPipDetail})]));
    this.dialog_.replaceChildren(
        h('header', null,
            h('h2', {id: 'cp-title'}, s.customizeTitle),
            h('button', {class: 'icon-button', 'aria-label': s.customizeClose,
              'data-key': 'close', onclick: () => this.close()}, icon(...ICONS.close))),
        this.body_,
        this.footer_());
    this.body_.scrollTop = scroll;
    if (focusKey) {
      this.shadowRoot.querySelector(`[data-key="${CSS.escape(focusKey)}"]`)?.focus();
    }
  }

  section_(id, title, content) {
    return h('details', {
      open: this.openSections_.has(id),
      ontoggle: (e) => e.target.open ? this.openSections_.add(id) : this.openSections_.delete(id),
    }, h('summary', {'data-key': 'summary-' + id}, title), h('div', {class: 'section'}, content));
  }

  managed_(text) {
    return h('p', {class: 'managed'}, icon(...ICONS.lock), text || this.str.customizeManaged);
  }

  segmented_(key, label, options, current, onchange, disabled = false) {
    const name = 'cp-' + key;
    return h('fieldset', {disabled},
        h('legend', {class: 'label'}, label),
        h('div', {class: 'segmented'}, options.map(([value, text]) => h('label', null,
            h('input', {type: 'radio', class: 'vh', name, value: String(value),
              'data-key': `${key}-${value}`, checked: value === current,
              onchange: () => onchange(value)}),
            h('span', {title: text}, text)))));
  }

  toggle_(key, title, checked, onchange, {disabled = false, detail = ''} = {}) {
    const id = 'cp-t-' + key;
    return h('div', {class: 'row'},
        h('label', {class: 'text', for: id},
            h('span', {class: 'title'}, title),
            detail ? h('span', {class: 'note'}, detail) : null),
        h('input', {type: 'checkbox', role: 'switch', class: 'switch', id, checked, disabled,
          'data-key': key, onchange: (e) => onchange(e.target.checked)}));
  }

  // Appearance and themes.

  appearance_() {
    const s = this.str;
    const st = this.state;
    const customs = st.customThemes || [];
    const selected = st.followDevice ? '' : st.selection;
    const colorsLocked = st.policyColor;
    const swatch = (id, name, colors, onpick) => {
      const chip = h('span', {class: 'chip', 'aria-hidden': 'true'});
      colors.forEach((c, i) => chip.style.setProperty(`--c${i + 1}`, c));
      return h('label', {class: 'swatch', title: name},
          h('input', {type: 'radio', class: 'vh', name: 'cp-theme', value: id,
            'aria-label': name, 'data-key': 'theme-' + id, checked: id === selected,
            onchange: onpick}),
          chip);
    };
    const selectedCustom = customs.find((t) => 'custom:' + t.id === selected);
    return [
      this.segmented_('mode', s.customizeMode, [
        [ColorScheme.LIGHT, s.customizeModeLight],
        [ColorScheme.DARK, s.customizeModeDark],
        [ColorScheme.DEVICE, s.customizeModeDevice],
      ], st.colorScheme, (v) => this.proxy.setColorScheme(v), st.colorSchemeManaged),
      st.colorSchemeManaged ? this.managed_() : null,
      h('fieldset', {disabled: colorsLocked},
          h('legend', {class: 'label'}, s.customizeColors),
          h('div', {class: 'swatches'},
              PRESETS.map((p) => swatch(p.id, s[p.key], swatchColors(p.seed),
                  () => this.proxy.applyTheme(p.id, p.seed, p.variant, !!p.grayscale))),
              customs.map((t) => swatch('custom:' + t.id, t.name,
                  swatchColors(t.primary, t.secondary),
                  () => this.proxy.applyTheme('custom:' + t.id, t.primary, t.variant, false))),
              h('button', {class: 'add', type: 'button', 'aria-label': s.customizeCreateTheme,
                title: s.customizeCreateTheme, 'data-key': 'create-theme',
                disabled: colorsLocked || customs.length >= 24,
                onclick: () => this.startEditor_(null)}, icon(...ICONS.plus)))),
      selectedCustom && !this.editor_ ? h('div', {class: 'theme-actions'},
          h('button', {class: 'text', type: 'button', 'data-key': 'edit-theme',
            onclick: () => this.startEditor_(selectedCustom)}, s.customizeEditTheme),
          h('button', {class: 'text danger', type: 'button', 'data-key': 'delete-theme',
            onclick: () => this.proxy.deleteCustomTheme(selectedCustom.id)},
              s.customizeDeleteTheme)) : null,
      this.editor_ ? this.editorView_() : null,
      colorsLocked ? this.managed_(s.customizePolicyColor) : null,
      st.followDeviceSupported ? this.toggle_('follow-device', s.customizeFollowDevice,
          st.followDevice, (on) => this.proxy.setFollowDeviceColors(on),
          {disabled: colorsLocked, detail: s.customizeFollowDeviceDetail}) : null,
    ];
  }

  startEditor_(theme) {
    this.editor_ = theme ?
        {id: theme.id, name: theme.name, primary: theme.primary,
         secondary: theme.secondary || '', variant: theme.variant} :
        {id: null, name: '', primary: '#5b5fc7', secondary: '', variant: Variant.TONAL};
    this.editorError_ = '';
    this.render_();
    this.shadowRoot.querySelector('[data-key="editor-name"]')?.focus();
  }

  colorField_(key, label, value, optional) {
    const s = this.str;
    const id = 'cp-' + key;
    const valid = (optional && value === '') || isHexColor(value);
    const set = (v) => {
      this.editor_[key] = v;
      this.refreshPreview_();
    };
    return h('div', {class: 'field'},
        h('label', {for: id}, label),
        h('div', {class: 'color-field'},
            h('input', {type: 'color', value: isHexColor(value) ? value : '#5b5fc7',
              'aria-label': label, 'data-key': key + '-picker',
              oninput: (e) => {
                set(e.target.value);
                const text = this.shadowRoot.getElementById(id);
                text.value = e.target.value;
                text.removeAttribute('aria-invalid');
              }}),
            h('input', {type: 'text', id, value, dir: 'ltr', spellcheck: 'false',
              maxlength: 7, placeholder: optional ? '' : '#5b5fc7', 'data-key': key,
              'aria-invalid': valid ? null : 'true', 'aria-describedby': id + '-error',
              oninput: (e) => set(e.target.value.trim())})),
        h('p', {class: 'error', id: id + '-error', role: 'alert'},
            valid ? '' : s.customizeInvalidColor));
  }

  editorView_() {
    const s = this.str;
    const e = this.editor_;
    return h('form', {class: 'editor', novalidate: true,
      onsubmit: (ev) => {
        ev.preventDefault();
        this.saveEditor_();
      }},
        h('div', {class: 'field'},
            h('label', {for: 'cp-editor-name'}, s.customizeThemeName),
            h('input', {type: 'text', id: 'cp-editor-name', value: e.name, maxlength: 40,
              dir: 'auto', 'data-key': 'editor-name',
              'aria-invalid': this.editorError_ === 'name' ? 'true' : null,
              oninput: (ev) => {
                e.name = ev.target.value;
              }}),
            this.editorError_ === 'name' ?
                h('p', {class: 'error', role: 'alert'}, s.customizeInvalidName) : null),
        this.colorField_('primary', s.customizeThemePrimary, e.primary, false),
        this.colorField_('secondary', s.customizeThemeSecondary, e.secondary, true),
        h('p', {class: 'note'}, s.customizeThemeSecondaryDetail),
        this.segmented_('variant', s.customizeThemeStyle, [
          [Variant.TONAL, s.customizeStyleTonal], [Variant.NEUTRAL, s.customizeStyleNeutral],
          [Variant.VIBRANT, s.customizeStyleVibrant],
          [Variant.EXPRESSIVE, s.customizeStyleExpressive],
        ], e.variant, (v) => {
          e.variant = v;
        }),
        h('div', null, h('p', {class: 'label'}, s.customizePreview), this.preview_()),
        h('div', {class: 'actions'},
            h('button', {class: 'text', type: 'button', 'data-key': 'editor-cancel',
              onclick: () => {
                this.editor_ = null;
                this.render_();
              }}, s.customizeCancel),
            h('button', {class: 'filled', type: 'submit', 'data-key': 'editor-save'},
                s.customizeSave)));
  }

  // A miniature window in the edited colors (display only: the browser derives
  // its real palette from the main color).
  preview_() {
    const e = this.editor_;
    const primary = isHexColor(e.primary) ? e.primary : '#5b5fc7';
    const [, light, dark] = swatchColors(primary, e.secondary);
    const box = h('div', {class: 'preview', 'aria-hidden': 'true', id: 'cp-preview'},
        h('div', {class: 'bar'},
            h('span', {class: 'tab'}, 'Nadhr'), h('span', {class: 'tab'}, 'نظر')),
        h('div', {class: 'page'},
            h('span', {class: 'button'}, '✓'), h('span', {class: 'button'}, 'Aa')));
    const [bar, page] = box.children;
    bar.style.background = light;
    bar.children[0].style.background = '#ffffff';
    bar.children[0].style.color = dark;
    bar.children[1].style.color = onColor(light);
    page.style.background = '#ffffff';
    page.children[0].style.background = primary;
    page.children[0].style.color = onColor(primary);
    page.children[1].style.background = light;
    page.children[1].style.color = onColor(light);
    return box;
  }

  refreshPreview_() {
    this.shadowRoot.getElementById('cp-preview')?.replaceWith(this.preview_());
  }

  async saveEditor_() {
    const e = this.editor_;
    if (!e.name.trim()) {
      this.editorError_ = 'name';
      this.render_();
      this.shadowRoot.querySelector('[data-key="editor-name"]')?.focus();
      return;
    }
    if (!isHexColor(e.primary) || (e.secondary !== '' && !isHexColor(e.secondary))) {
      this.render_();
      this.shadowRoot.querySelector('[aria-invalid="true"]')?.focus();
      return;
    }
    const result = await this.proxy.saveCustomTheme({
      ...(e.id ? {id: e.id} : {}), name: e.name.trim(), primary: e.primary.toLowerCase(),
      secondary: e.secondary.toLowerCase(), variant: e.variant,
    });
    if (result && result.id) {
      this.editor_ = null;
      this.proxy.applyTheme('custom:' + result.id, e.primary.toLowerCase(), e.variant, false);
    } else {
      this.editorError_ = result && result.error === 'name' ? 'name' : '';
    }
    this.render_();
  }

  // Layout.

  layout_() {
    const st = this.state;
    const picker = h('nadhr-layout-picker');
    picker.strings = {...st.strings, label: this.str.customizeLayout};
    picker.value = st.layout;
    picker.disabled = st.layoutManaged;
    picker.addEventListener('layout-change', (e) => this.proxy.setLayout(e.detail.value));
    return [picker, st.layoutManaged ? this.managed_() : null];
  }

  option_(key) {
    const layout = this.state.layout;
    const own = (this.state.layoutOptions || {})[String(layout)] || {};
    return key in own ? own[key] : (LAYOUT_DEFAULTS[layout] || {})[key];
  }

  layoutOptions_() {
    const s = this.str;
    const layout = this.state.layout;
    const set = (key) => (value) => this.proxy.setLayoutOption(layout, key, value);
    const controls = [];
    if ([Layout.CLASSIC, Layout.DYNAMIC, Layout.COMPACT].includes(layout)) {
      controls.push(this.segmented_('density', s.customizeDensity, [
        ['compact', s.customizeDensityCompact], ['comfortable', s.customizeDensityComfortable],
      ], this.option_('density'), set('density')));
      controls.push(this.segmented_('bookmarks', s.customizeBookmarks, [
        ['always', s.customizeBookmarksAlways], ['ntp', s.customizeBookmarksNtp],
        ['hidden', s.customizeBookmarksHidden],
      ], this.option_('bookmarks'), set('bookmarks')));
      if (layout !== Layout.DYNAMIC) {
        controls.push(this.toggle_('opt-home', s.customizeHome, this.option_('home'),
            set('home')));
      }
      if (layout === Layout.COMPACT) {
        controls.push(this.toggle_('opt-forward', s.customizeForward,
            this.option_('forward'), set('forward')));
      }
    } else if (layout === Layout.VERTICAL) {
      controls.push(this.segmented_('width', s.customizeWidth, [
        ['narrow', s.customizeWidthNarrow], ['normal', s.customizeWidthNormal],
        ['wide', s.customizeWidthWide],
      ], this.option_('width'), set('width')));
      controls.push(this.toggle_('opt-collapse', s.customizeAutoCollapse,
          this.option_('auto_collapse'), set('auto_collapse')));
      controls.push(h('p', {class: 'note'}, s.customizeSidebarSide));
    } else if (layout === Layout.FOCUS) {
      const autoHide = this.option_('auto_hide');
      controls.push(this.toggle_('opt-autohide', s.customizeAutoHide, autoHide,
          set('auto_hide')));
      controls.push(this.toggle_('opt-hover', s.customizeRevealHover,
          this.option_('reveal_on_hover'), set('reveal_on_hover'), {disabled: !autoHide}));
      controls.push(h('p', {class: 'note'}, s.customizeRevealKeyboard));
    }
    controls.push(h('div', null, h('button', {class: 'outline', type: 'button',
      'data-key': 'reset-layout', onclick: () => this.proxy.resetLayout(layout)},
        s.customizeResetLayout)));
    return controls;
  }

  // Toolbar.

  toolbar_() {
    const s = this.str;
    const st = this.state;
    return [
      h('p', {class: 'note'}, s.customizeToolbarDetail),
      TOOLBAR_ITEMS.map(([id, key]) => this.toggle_('tb-' + id, s[key],
          !!st.toolbar[id], (on) => this.proxy.setToolbarItem(id, on),
          {disabled: !!st.toolbarManaged[id]})),
    ];
  }

  // New Tab and shortcuts.

  newTab_() {
    const s = this.str;
    const st = this.state;
    const controls = [this.toggle_('show-shortcuts', s.customizeShowShortcuts,
        st.shortcutsVisible, (on) => this.proxy.setShortcutsVisible(on))];
    if (!st.shortcutsVisible) {
      return controls;
    }
    controls.push(h('fieldset', {class: 'choice-cards'},
        h('legend', {class: 'vh'}, s.customizeShowShortcuts),
        [[0, s.customizeShortcutsMostVisited, s.customizeShortcutsMostVisitedDetail],
         [1, s.customizeShortcutsMine, s.customizeShortcutsMineDetail]].map(
            ([mode, title, detail]) => h('label', null,
                h('input', {type: 'radio', name: 'cp-shortcuts-mode', value: String(mode),
                  'data-key': 'shortcuts-mode-' + mode, checked: st.shortcutsMode === mode,
                  onchange: () => this.proxy.setShortcutsMode(mode)}),
                h('span', null, h('span', null, title), h('span', {class: 'detail'}, detail))))));
    if (st.shortcutsMode === 1) {
      controls.push(this.shortcutEditor_());
    }
    return controls;
  }

  shortcutEditor_() {
    const s = this.str;
    const list = this.state.shortcuts || [];
    const save = (next) => this.proxy.setShortcuts(next);
    const move = (i, by) => {
      const next = list.slice();
      [next[i], next[i + by]] = [next[i + by], next[i]];
      save(next);
    };
    const draft = this.shortcutDraft_;
    return h('div', {class: 'section', style: null},
        h('ul', {class: 'shortcuts'}, list.map((item, i) => h('li', null,
            h('span', {class: 'text'},
                h('span', {class: 'title', dir: 'auto'}, item.title || item.url),
                h('span', {class: 'url', dir: 'ltr'}, item.url)),
            h('button', {class: 'icon-button', type: 'button', 'aria-label': s.customizeShortcutUp,
              'data-key': `up-${i}`, disabled: i === 0, onclick: () => move(i, -1)},
                icon(...ICONS.up)),
            h('button', {class: 'icon-button', type: 'button',
              'aria-label': s.customizeShortcutDown, 'data-key': `down-${i}`,
              disabled: i === list.length - 1, onclick: () => move(i, 1)}, icon(...ICONS.down)),
            h('button', {class: 'icon-button', type: 'button',
              'aria-label': s.customizeShortcutRemove, 'data-key': `remove-${i}`,
              onclick: () => save(list.filter((_, j) => j !== i))}, icon(...ICONS.remove))))),
        h('form', {class: 'editor', novalidate: true, onsubmit: (e) => {
          e.preventDefault();
          let url = draft.url.trim();
          if (url && !/^[a-z][a-z0-9+.-]*:/i.test(url)) {
            url = 'https://' + url;
          }
          let valid = false;
          try {
            const parsed = new URL(url);
            valid = parsed.protocol === 'https:' || parsed.protocol === 'http:';
          } catch (err) {
            valid = false;
          }
          if (list.length >= MAX_SHORTCUTS) {
            draft.error = s.customizeShortcutsFull;
          } else if (!valid) {
            draft.error = s.customizeInvalidUrl;
          } else {
            this.shortcutDraft_ = {url: '', title: '', error: ''};
            save([...list, {url, title: draft.title.trim()}]);
            return;
          }
          this.render_();
          this.shadowRoot.querySelector('[data-key="shortcut-url"]')?.focus();
        }},
            h('div', {class: 'field'},
                h('label', {for: 'cp-shortcut-url'}, s.customizeShortcutUrl),
                h('input', {type: 'url', id: 'cp-shortcut-url', dir: 'ltr', value: draft.url,
                  'data-key': 'shortcut-url', 'aria-invalid': draft.error ? 'true' : null,
                  'aria-describedby': 'cp-shortcut-error',
                  oninput: (e) => {
                    draft.url = e.target.value;
                  }}),
                h('p', {class: 'error', id: 'cp-shortcut-error', role: 'alert'}, draft.error)),
            h('div', {class: 'field'},
                h('label', {for: 'cp-shortcut-title'}, s.customizeShortcutTitle),
                h('input', {type: 'text', id: 'cp-shortcut-title', dir: 'auto', maxlength: 100,
                  value: draft.title, 'data-key': 'shortcut-title',
                  oninput: (e) => {
                    draft.title = e.target.value;
                  }})),
            h('div', {class: 'actions'},
                h('button', {class: 'filled', type: 'submit', 'data-key': 'shortcut-add',
                  disabled: list.length >= MAX_SHORTCUTS}, s.customizeShortcutAdd))));
  }

  footer_() {
    const s = this.str;
    if (this.confirmReset_) {
      return h('footer', null,
          h('button', {class: 'text', type: 'button', 'data-key': 'reset-cancel',
            onclick: () => {
              this.confirmReset_ = false;
              this.render_();
            }}, s.customizeCancel),
          h('button', {class: 'filled', type: 'button', 'data-key': 'reset-confirm',
            onclick: () => {
              this.confirmReset_ = false;
              this.editor_ = null;
              this.proxy.resetAll();
              this.render_();
            }}, s.customizeReset));
    }
    return h('footer', null,
        h('button', {class: 'outline', type: 'button', 'data-key': 'reset',
          onclick: () => {
            this.confirmReset_ = true;
            this.render_();
            this.shadowRoot.querySelector('[data-key="reset-confirm"]')?.focus();
          }}, s.customizeReset));
  }
}

if (!customElements.get('nadhr-customize-panel')) {
  customElements.define('nadhr-customize-panel', NadhrCustomizePanel);
}

