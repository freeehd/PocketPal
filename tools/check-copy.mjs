#!/usr/bin/env node
// PocketPal copy lint — enforces the voice rules in docs/DESIGN_LANGUAGE.md.
//
// Scope: user-visible strings passed to U8g2 draw calls and to the snprintf
// buffers that are drawn immediately afterwards. Parsing the firmware as text
// keeps the rule set reviewable and dependency-free (CI runs plain node).
//
// Usage:
//   node tools/check-copy.mjs            # report + exit 1 on errors
//   node tools/check-copy.mjs --list     # every finding, grouped by rule
//   node tools/check-copy.mjs --quiet    # exit code only
//
// Severity: error = violates the voice spec, warn = unclear/needs a human,
// info = baseline debt that is accepted for now (counted, not failed).

import { readFileSync } from 'node:fs';

const SRC = process.argv.includes('--file')
  ? process.argv[process.argv.indexOf('--file') + 1]
  : 'src/main.cpp';
const LIST = process.argv.includes('--list');
const QUIET = process.argv.includes('--quiet');

// Strings that are technical tokens, proper nouns, units or single glyphs.
// Lowercasing these would be wrong even under a lowercase-only rule.
const ALLOW = new Set([
  'OK', 'OFF', 'ON', 'GPIO', 'XP', 'QR', 'Wi-Fi', 'WI-FI', '2x', '2X',
  'Z', 'B', 'Tilt', 'Haptics',
]);
// Time/quantity patterns that are not label-colons.
const NOT_LABEL = /^\d|:\d\d|^%|^\d+%|^\d+:\d+$/;

const RULES = {
  titlecase:   { sev: 'error', why: 'UI copy is sentence-lowercase; a leading capital is a label, not a voice.' },
  colonlabel:  { sev: 'error', why: 'No "Label: value" grammar in UI copy. Use the value plus a shape, or a verb.' },
  doublespace: { sev: 'error', why: 'Double spaces were used to fake a column gap; use x coordinates.' },
  bang:        { sev: 'error', why: 'Copy is dry. State the fact; no exclamation marks.' },
  capsword:    { sev: 'warn',  why: 'Sustained caps read as a system error, not as the companion speaking.' },
  hintcase:    { sev: 'error', why: 'One affordance, one spelling: the tap hint must render identically everywhere.' },
  longhint:    { sev: 'warn',  why: 'A footer hint over ~18 glyphs competes with the status it sits beside.' },
};

const findings = [];
function add(rule, line, col, text, extra) {
  findings.push({ rule, line, col, text, extra });
}

const src = readFileSync(SRC, 'utf8').split('\n');

// U8g2 string-argument calls, and the buffers drawn right after.
const DRAW_CALL = /\b(?:drawStr|drawUTF8|drawButtonUTF8|fitText|rightText|drawStr90)\s*\(/;

for (let i = 0; i < src.length; i++) {
  const line = src[i];
  const codeOnly = line.replace(/\/\/.*$/, '');
  const isDraw = DRAW_CALL.test(codeOnly);
  const isFmt = /snprintf\s*\(/.test(codeOnly);
  if (!isDraw && !isFmt) continue;
  // Only the literals that are drawn: for snprintf, the format string is copy
  // only when the call is immediately followed by a draw of that buffer, which
  // is checked by looking at the next 6 lines.
  if (isFmt && !isDraw) {
    const window = src.slice(i, i + 7).join('\n');
    if (!DRAW_CALL.test(window)) continue;
  }
  const re = /"((?:[^"\\]|\\.)*)"/g;
  let m;
  while ((m = re.exec(codeOnly))) {
    const s = m[1];
    if (s.length < 2 || ALLOW.has(s)) continue;
    const col = m.index + 1;
    const letters = s.replace(/[^A-Za-z]/g, '');
    if (!letters) continue;

    // R1 leading capital (skip format specs / units / numbers at the start)
    if (/^[A-Z][a-z]/.test(s) || (/^[A-Z][a-z]+ [a-z]/.test(s))) add('titlecase', i + 1, col, s);

    // R2 label colon: "Foo:" or "Foo: %s" at the head of the string
    if (/^[A-Za-z][A-Za-z ]{1,14}:\s/.test(s) && !NOT_LABEL.test(s)) add('colonlabel', i + 1, col, s);
    if (/^[A-Z][a-z]+:$/.test(s)) add('colonlabel', i + 1, col, s);

    // R3 double space
    if (/ {2,}/.test(s)) add('doublespace', i + 1, col, s);

    // R4 exclamation
    if (/!/.test(s) && /\s/.test(s)) add('bang', i + 1, col, s);

    // R5 sustained caps (2+ words all-caps, or a 4+ letter all-caps word)
    if (/\b[A-Z]{4,}\b/.test(letters) && /\b[A-Z]{4,}\b/.test(s)) add('capsword', i + 1, col, s);
    if (/\b[A-Z]{2,}\b.*\b[A-Z]{2,}\b/.test(s) && s === s.toUpperCase() && letters.length > 4) add('capsword', i + 1, col, s);

    // R6 hint spelling drift
    if (/\b2x\b/i.test(s)) {
      const token = s.match(/2x\s*[A-Za-z]+/i);
      if (token && /2x\s+[A-Z]/.test(token[0])) add('hintcase', i + 1, col, s, token[0]);
      if (token && token[0].length > 12) add('longhint', i + 1, col, s, token[0]);
    }
  }
}

// R6b across the file: the same hint token spelled with different casing.
const hintForms = new Map();
for (const f of findings) if (f.rule === 'hintcase') hintForms.set(f.extra.trim(), (hintForms.get(f.extra.trim()) || 0) + 1);

const byRule = {};
{
  const seen = new Set();
  for (const f of findings) {
    const key = `${f.rule}|${f.line}|${f.text}`;
    if (seen.has(key)) continue;
    seen.add(key);
    (byRule[f.rule] ||= []).push(f);
  }
}
const deduped = Object.values(byRule).flat();
const errors = deduped.filter(f => RULES[f.rule].sev === 'error').length;
const warns = deduped.filter(f => RULES[f.rule].sev === 'warn').length;

if (!QUIET) {
  const order = ['titlecase', 'colonlabel', 'capsword', 'bang', 'doublespace', 'hintcase', 'longhint'];
  console.log(`\nPocketPal copy lint — ${SRC}`);
  console.log(`${deduped.length} findings (${errors} error, ${warns} warn)\n`);
  for (const rule of order) {
    const list = byRule[rule] || [];
    if (!list.length) continue;
    console.log(`${RULES[rule].sev === 'error' ? 'error' : ' warn'}  ${rule}: ${list.length}`);
    console.log(`      ${RULES[rule].why}`);
    if (LIST) for (const f of list) console.log(`      ${SRC}:${f.line}:${f.col}  "${f.text}"`);
    else for (const f of list.slice(0, 4)) console.log(`      ${SRC}:${f.line}  "${f.text}"`);
    console.log('');
  }
  if (hintForms.size) console.log(`hint spellings in use: ${[...hintForms.keys()].map(k => JSON.stringify(k)).join(', ')}\n`);
}

process.exit(errors ? 1 : 0);