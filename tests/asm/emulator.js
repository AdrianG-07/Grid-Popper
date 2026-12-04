'use strict';
// Loads the RV32IM core (assembler + CPU + VGA) from the MustyV-Playground
// page, so the tests run the same core the Playground runs. The core's first
// <script> block has no DOM use and exports itself through `module.exports`.

const fs = require('fs');
const path = require('path');

const ROOT = path.resolve(__dirname, '..', '..');
const PLAYGROUND = path.join(ROOT, '.claude-docs', 'MustyV-Playground.html');

function loadCore() {
  const html = fs.readFileSync(PLAYGROUND, 'utf8');
  const m = html.match(/<script[^>]*>([\s\S]*?)<\/script>/);
  if (!m) throw new Error('no core <script> found in ' + PLAYGROUND);
  const mod = { exports: {} };
  new Function('module', m[1])(mod);
  return mod.exports;
}

module.exports = { loadCore, ROOT };
