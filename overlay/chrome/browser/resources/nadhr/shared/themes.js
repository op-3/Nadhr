// Copyright 2026 The Nadhr Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// Nadhr's color theme presets. Each is a seed color and a palette style for
// Chromium's dynamic color (ThemeService user color + BrowserColorVariant):
// the browser derives every surface, text and state color from them, in both
// light and dark mode, with Material's contrast-safe tones. Nothing here is
// applied by hand.

// ui::mojom::BrowserColorVariant values.
export const Variant = {TONAL: 1, NEUTRAL: 2, VIBRANT: 3, EXPRESSIVE: 4};

export const DEFAULT_THEME = 'indigo';

export const PRESETS = [
  {id: 'indigo', key: 'themeIndigo', seed: '#5b5fc7', variant: Variant.TONAL},
  {id: 'ocean', key: 'themeOcean', seed: '#2f6fdb', variant: Variant.TONAL},
  {id: 'slate', key: 'themeSlate', seed: '#5a6b8c', variant: Variant.NEUTRAL},
  {id: 'teal', key: 'themeTeal', seed: '#0f8b8d', variant: Variant.TONAL},
  {id: 'emerald', key: 'themeEmerald', seed: '#1e9e6a', variant: Variant.TONAL},
  {id: 'forest', key: 'themeForest', seed: '#2e6b3a', variant: Variant.TONAL},
  {id: 'olive', key: 'themeOlive', seed: '#7a7a2e', variant: Variant.TONAL},
  {id: 'amber', key: 'themeAmber', seed: '#d9921a', variant: Variant.TONAL},
  {id: 'terracotta', key: 'themeTerracotta', seed: '#c4623d', variant: Variant.TONAL},
  {id: 'rose', key: 'themeRose', seed: '#d94f7a', variant: Variant.TONAL},
  {id: 'burgundy', key: 'themeBurgundy', seed: '#8c2340', variant: Variant.TONAL},
  {id: 'violet', key: 'themeViolet', seed: '#7b4fd6', variant: Variant.TONAL},
  {id: 'lavender', key: 'themeLavender', seed: '#9c8fe0', variant: Variant.NEUTRAL},
  {id: 'graphite', key: 'themeGraphite', seed: '#4a4f57', variant: Variant.NEUTRAL},
  {id: 'neutral', key: 'themeNeutral', seed: '#7a7a7a', variant: Variant.NEUTRAL,
   grayscale: true},
  {id: 'midnight', key: 'themeMidnight', seed: '#23366b', variant: Variant.TONAL},
];

const HEX = /^#[0-9a-fA-F]{6}$/;

export function isHexColor(text) {
  return HEX.test(text);
}

function rgb(hex) {
  const n = parseInt(hex.slice(1), 16);
  return [(n >> 16) & 255, (n >> 8) & 255, n & 255];
}

function toHex(channels) {
  return '#' + channels.map((c) => Math.round(c).toString(16).padStart(2, '0')).join('');
}

// `amount` of `towards` mixed into `hex` (display only: swatches, preview).
export function mix(hex, towards, amount) {
  const a = rgb(hex);
  const b = rgb(towards);
  return toHex(a.map((c, i) => c + (b[i] - c) * amount));
}

// WCAG relative luminance and contrast ratio.
function luminance(hex) {
  const [r, g, b] = rgb(hex).map((c) => {
    const s = c / 255;
    return s <= 0.03928 ? s / 12.92 : ((s + 0.055) / 1.055) ** 2.4;
  });
  return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

export function contrast(a, b) {
  const [x, y] = [luminance(a), luminance(b)].sort((p, q) => q - p);
  return (x + 0.05) / (y + 0.05);
}

// Text color with the better contrast on `hex`.
export function onColor(hex) {
  return contrast(hex, '#ffffff') >= contrast(hex, '#1f1f1f') ? '#ffffff' : '#1f1f1f';
}

// The three swatch regions of a theme: its color, a light and a dark tone.
export function swatchColors(seed, secondary) {
  return [seed, secondary && isHexColor(secondary) ? secondary : mix(seed, '#ffffff', 0.6),
    mix(seed, '#000000', 0.45)];
}
