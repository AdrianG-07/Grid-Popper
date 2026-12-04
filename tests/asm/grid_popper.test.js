'use strict';
// Tests for src/grid_popper.s. The program runs on the MustyV RV32IM core
// (see emulator.js). Key presses go into the same key buffer the Playground
// uses; after each press the framebuffer is compared with a model of the spec.
// Screenshots of the emulated screen are written to tests/screenshots/.

const { test, describe } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('fs');
const path = require('path');
const { loadCore, ROOT } = require('./emulator');
const { encodePNG } = require('./png');

const RV = loadCore();
const SRC = path.join(ROOT, 'src', 'grid_popper.s');
const IMG = RV.assemble(fs.readFileSync(SRC, 'utf8'));
const LOOP = IMG.symbols.main_loop;          // the poll loop: one pass per key check
const SHOTS = path.join(__dirname, '..', 'screenshots');

const N = 8, TOTAL = 64;
const KEY_ENTER = 13, KEY_BACK = 8;
const C_BLACK = 0, C_WHITE = 1, C_LINE = 9;
const STEP_LIMIT = 20000000;

// ---- layout from the spec: cell = (min - 1) / N, size = N * cell + 1 ----
function layout(W, H) {
  const cell = Math.floor((Math.min(W, H) - 1) / N);
  const size = N * cell + 1;
  return { cell, size, x0: Math.floor((W - size) / 2), y0: Math.floor((H - size) / 2) };
}

// ---- a machine: the CPU with the program loaded and running ----
class Machine {
  constructor(W, H) {
    this.W = W;
    this.H = H;
    this.lay = layout(W, H);
    this.cpu = new RV.CPU({ fbW: W, fbH: H });
    this.cpu.loadImage(IMG);
    // boot: run setup_grid and draw_grid until the loop starts
    this.stepUntilLoop();
    this.model = 0; // tiles filled (count in the program)
  }

  stepUntilLoop() {
    const cpu = this.cpu;
    let n = 0;
    while ((cpu.pc >>> 0) !== LOOP) {
      cpu.step();
      if (cpu.fault) throw new Error('CPU fault: ' + cpu.fault.msg);
      if (++n > STEP_LIMIT) throw new Error('program did not reach main loop');
    }
  }

  // leave the loop, then run until the next pass of the loop: one full poll
  settle() {
    this.cpu.step();
    this.stepUntilLoop();
  }

  press(code) {
    this.cpu.dev.keyBuf.push(code);
    this.settle();
  }

  // hold a key: the key stays down while its repeats are queued, then is released
  hold(code, repeats) {
    const cpu = this.cpu;
    cpu.dev.key = code;
    cpu.dev.keyBuf.push(code, ...Array(repeats).fill(code));
    let n = 0;
    while (cpu.dev.keyBuf.length && n++ < STEP_LIMIT) {
      cpu.step();
      if (cpu.fault) throw new Error('CPU fault: ' + cpu.fault.msg);
    }
    for (let i = 0; i < 2000; i++) cpu.step();   // program waits while the key is down
    cpu.dev.key = 0;
    this.settle();
  }

  enter() { this.press(KEY_ENTER); this.model = this.model === TOTAL ? 0 : this.model + 1; }
  backspace() { this.press(KEY_BACK); if (this.model > 0) this.model--; }

  pixel(x, y) { return this.cpu.fb[y * this.W + x]; }

  rgb(index) {
    const c = this.cpu.palette[index] >>> 0;
    return [(c >> 16) & 255, (c >> 8) & 255, c & 255];
  }

  // expected colour of the grid square at (x, y), or null outside it
  expect(x, y) {
    const { cell, size, x0, y0 } = this.lay;
    if (x < x0 || y < y0 || x >= x0 + size || y >= y0 + size) return null;
    const lx = x - x0, ly = y - y0;
    if (lx % cell === 0 || ly % cell === 0) return C_LINE;
    const n = Math.floor(ly / cell) * N + (N - 1 - Math.floor(lx / cell));
    return n < this.model ? C_BLACK : C_WHITE;
  }

  // compare the whole grid square with the model; returns mismatches
  mismatches(limit = 5) {
    const { size, x0, y0 } = this.lay;
    const bad = [];
    for (let y = y0; y < y0 + size; y++) {
      for (let x = x0; x < x0 + size; x++) {
        const want = this.expect(x, y);
        const got = this.pixel(x, y);
        if (got !== want) {
          bad.push(`(${x},${y}) got ${got} want ${want}`);
          if (bad.length >= limit) return bad;
        }
      }
    }
    return bad;
  }

  assertFrame(msg) {
    const bad = this.mismatches();
    assert.deepEqual(bad, [], `${msg}: grid does not match the model (count ${this.model})`);
  }

  // tile n's centre colour, in reference order
  tileColor(n) {
    const { cell, x0, y0 } = this.lay;
    const row = Math.floor(n / N), col = N - 1 - (n % N);
    return this.pixel(x0 + col * cell + Math.floor(cell / 2), y0 + row * cell + Math.floor(cell / 2));
  }

  // the framebuffer as RGB, scaled up for viewing
  screenshot(scale = 2) {
    const W = this.W, H = this.H;
    const out = new Uint8Array(W * H * scale * scale * 3);
    for (let y = 0; y < H * scale; y++) {
      for (let x = 0; x < W * scale; x++) {
        const [r, g, b] = this.rgb(this.pixel(Math.floor(x / scale), Math.floor(y / scale)));
        const o = (y * W * scale + x) * 3;
        out[o] = r; out[o + 1] = g; out[o + 2] = b;
      }
    }
    return encodePNG(W * scale, H * scale, out);
  }
}

function save(name, m) {
  fs.mkdirSync(SHOTS, { recursive: true });
  const file = path.join(SHOTS, name);
  fs.writeFileSync(file, m.screenshot(2));
  return file;
}

// ---- tests ----
describe('startup layout', () => {
  for (const [W, H] of [[128, 96], [160, 120], [192, 144], [320, 200], [320, 240], [640, 480]]) {
    test(`grid is centred and drawn at ${W}x${H}`, () => {
      const m = new Machine(W, H);
      const { size, x0, y0 } = m.lay;
      assert.ok(size <= Math.min(W, H), 'grid fits the monitor');
      assert.ok(Math.abs(2 * x0 + size - W) <= 1, 'horizontally centred');
      assert.ok(Math.abs(2 * y0 + size - H) <= 1, 'vertically centred');
      m.assertFrame('startup');
      assert.equal(m.cpu.present, 1, 'draw_grid presents the frame once');
    });
  }
});

describe('tile placement at 320x240', () => {
  test('Enter fills the top-right tile first', () => {
    const m = new Machine(320, 240);
    m.enter();
    assert.equal(m.tileColor(0), C_BLACK);
    assert.equal(m.tileColor(1), C_WHITE);
    m.assertFrame('one tile');
  });

  test('tiles fill right to left, top to bottom, through all 64', () => {
    const m = new Machine(320, 240);
    for (let k = 1; k <= TOTAL; k++) {
      m.enter();
      assert.equal(m.tileColor(k - 1), C_BLACK, `tile ${k - 1} should be black`);
      m.assertFrame(`after ${k} Enter presses`);
    }
  });

  test('Enter on a full grid clears it and places no tile', () => {
    const m = new Machine(320, 240);
    for (let k = 0; k < TOTAL; k++) m.enter();
    m.enter();                        // clear
    assert.equal(m.model, 0);
    m.assertFrame('after clear');
    m.enter();                        // next press fills the top-right tile
    assert.equal(m.tileColor(0), C_BLACK);
    m.assertFrame('first tile after clear');
  });

  test('Backspace removes the last tile and does nothing when empty', () => {
    const m = new Machine(320, 240);
    m.enter(); m.enter(); m.enter();
    m.backspace();
    assert.equal(m.tileColor(2), C_WHITE);
    assert.equal(m.tileColor(1), C_BLACK);
    m.assertFrame('after backspace');
    m.backspace(); m.backspace();
    m.assertFrame('all removed');
    m.backspace();                    // empty: nothing happens
    m.assertFrame('backspace on empty');
  });

  test('Enter after Backspace refills the removed tile', () => {
    const m = new Machine(320, 240);
    m.enter(); m.enter(); m.backspace(); m.enter();
    assert.equal(m.tileColor(1), C_BLACK);
    m.assertFrame('refill');
  });

  test('Backspace after a clear does nothing', () => {
    const m = new Machine(320, 240);
    for (let k = 0; k < TOTAL + 1; k++) m.enter();
    m.backspace();
    m.assertFrame('backspace on cleared grid');
  });
});

describe('input handling', () => {
  test('a key that is not Enter or Backspace changes nothing', () => {
    const m = new Machine(160, 120);
    m.press(97);                      // 'a'
    m.press(32);                      // space
    m.assertFrame('other keys');
  });

  test('holding Enter with auto-repeat counts as one press', () => {
    const m = new Machine(160, 120);
    m.hold(KEY_ENTER, 5);
    m.model = 1;                      // one Enter press = one tile
    m.assertFrame('held Enter');
    assert.equal(m.tileColor(0), C_BLACK);
    assert.equal(m.tileColor(1), C_WHITE);
  });

  test('two separate Enter presses each place one tile', () => {
    const m = new Machine(160, 120);
    m.enter();
    m.enter();
    m.assertFrame('two presses');
  });

  test('random sequence of Enter, Backspace and other keys matches the model', () => {
    const m = new Machine(160, 120);
    let seed = 2024;
    const rnd = () => (seed = (Math.imul(seed, 1103515245) + 12345) >>> 0) >>> 16;
    for (let step = 0; step < 300; step++) {
      const r = rnd() % 10;
      if (r < 6) m.enter();
      else if (r < 9) m.backspace();
      else m.press(120);              // 'x'
      m.assertFrame(`step ${step}`);
    }
  });
});

describe('screenshots', () => {
  test('save screenshots of the running program', () => {
    const files = [];
    const m = new Machine(128, 96);
    files.push(save('01-startup-128x96.png', m));

    const s = new Machine(320, 240);
    files.push(save('02-startup-320x240.png', s));
    for (let k = 0; k < 10; k++) s.enter();
    files.push(save('03-ten-tiles-320x240.png', s));
    for (let k = 0; k < 54; k++) s.enter();
    files.push(save('04-full-grid-320x240.png', s));
    s.enter();
    files.push(save('05-cleared-320x240.png', s));
    s.enter(); s.enter(); s.enter();
    s.backspace();
    files.push(save('06-backspace-320x240.png', s));
    s.assertFrame('screenshot scenes');

    for (const f of files) {
      const b = fs.readFileSync(f);
      assert.equal(b.subarray(1, 4).toString('ascii'), 'PNG', `${path.basename(f)} is a PNG`);
    }
  });
});
