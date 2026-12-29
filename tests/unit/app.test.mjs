// SPDX-License-Identifier: MPL-2.0
// The companion page's own part (app/web/emu/app.js) without a browser: node --test tests/unit/app.test.mjs
import assert from "node:assert/strict";
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import test, { after } from "node:test";
import { fileURLToPath, pathToFileURL } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "../..");

// Just enough of a page: every selector finds the same element again
class El {
  constructor() { this.kids = new Map(); this.on = {}; this.style = {}; this.value = ""; this.width = 810; this.height = 210; this.childElementCount = 0; }
  querySelector(q) { if (!this.kids.has(q)) this.kids.set(q, new El()); return this.kids.get(q); }
  addEventListener(type, fn) { (this.on[type] ||= []).push(fn); }
  fire(type) { for (const fn of this.on[type] || []) fn({ target: this }); }
  getContext() { return ctx2d; }
  insertAdjacentElement() {} insertBefore() {} append() {} appendChild() {} replaceChildren() {} remove() {}
}
const fills = [];             // [colour, x] of every rectangle drawn
const ctx2d = new Proxy({}, {
  get: (o, k) => (k in o ? o[k] : k === "fillRect" ? (x) => fills.push([o.fillStyle, x]) : () => {}),
});
const page = new El();
const created = [];
globalThis.document = {
  head: new El(), body: new El(),
  createElement: () => { const e = new El(); created.push(e); return e; },
  getElementById: (id) => (id === "speak" ? page : null),
  querySelector: (q) => page.querySelector(q),
};
const frames = [];
globalThis.requestAnimationFrame = (fn) => { frames.push(fn); };
/** the note the page asks for: the gold key of its small keyboard */
function goldNote() {
  fills.length = 0;
  frames.splice(0).at(-1)(performance.now());
  const x = fills.find(([c, at]) => c === "#ffd000" && at > 0)?.[1];   // (at 0: the hit line)
  return x === undefined ? null : [53, 55, 57, 59, 60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79][Math.round((x - 1) / (810 / 16))];
}

// app.js as fm1-base bundles it, its MIDI part replaced, its insides exported
const dir = mkdtempSync(join(tmpdir(), "lk-"));
after(() => rmSync(dir, { recursive: true, force: true }));
mkdirSync(join(dir, "parts"));
writeFileSync(join(dir, "parts/midi.js"), `
export const sent = [];
let heard = () => {};
export const toDevice = (b) => { sent.push([...b]); };
export const fromDevice = (fn) => { heard = fn; };
export const fromEmulator = (...b) => heard(Uint8Array.from(b));
`);
writeFileSync(join(dir, "app.mjs"), readFileSync(join(root, "app/web/emu/app.js"), "utf8") + `
export { BUILTIN_SONGS, parseNoteText, parseMidiFile, buildMidiFileFromRec, createBleDecoder,
         handleIncomingMidi, enableMultiUsbMidi, recBuffers, usbInputs, usbOutputs };
export const ui = () => uiRefs;
export const falling = () => fallingApi;
`);
writeFileSync(join(dir, "package.json"), '{"type":"module"}');
const midi = await import(pathToFileURL(join(dir, "parts/midi.js")));
const app = await import(pathToFileURL(join(dir, "app.mjs")));

function firmwareSongs() {
  const h = readFileSync(join(root, "app/songs.h"), "utf8");
  const pitch = Object.fromEntries([...h.matchAll(/(N_\w+)\s*=\s*(\d+)/g)].map((m) => [m[1], +m[2]]));
  const notes = Object.fromEntries([...h.matchAll(/song_note_t (S_\w+)\[\] = \{([\s\S]*?)\n\};/g)].map((m) =>
    [m[1], [...m[2].matchAll(/\{(\w+),(\d+)\}/g)].map((n) => ({ note: pitch[n[1]], dur: +n[2] }))]));
  return [...h.matchAll(/SONG_ENTRY\("([^"]+)",\s*"[^"]+",\s*(\d+),\s*\w+,\s*(S_\w+)/g)]
    .map((m) => ({ title: m[1], bpm: +m[2], notes: notes[m[3]] }));
}

const vlq = (n) => (n > 127 ? [(n >> 7) | 0x80, n & 0x7f] : [n]);
function smf(events, ppq = 480) {
  const trk = [...events.flat(), 0, 0xff, 0x2f, 0];
  return Uint8Array.from([0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, ppq >> 8, ppq & 0xff,
    0x4d, 0x54, 0x72, 0x6b, 0, 0, trk.length >> 8, trk.length & 0xff, ...trk]).buffer;
}
const tempo = (delta, us) => [...vlq(delta), 0xff, 0x51, 3, us >> 16, (us >> 8) & 0xff, us & 0xff];
const on = (delta, note) => [...vlq(delta), 0x90, note, 100];

test("the page's songs are the firmware's, note for note", () => {
  const fw = firmwareSongs();
  assert.equal(fw.length, 22);
  assert.deepEqual(app.BUILTIN_SONGS.map((s) => ({ title: s.title, bpm: s.bpm, notes: app.parseNoteText(s.seq) })), fw);
});

test("note text: flats, range, length", () => {
  assert.deepEqual(app.parseNoteText("Cb4 Bb3:4 C2 C7:1 H4 E4:99"), [
    { note: 59, dur: 2 }, { note: 58, dur: 4 }, { note: 60, dur: 2 }, { note: 72, dur: 1 }, { note: 64, dur: 8 },
  ]);
  assert.equal(app.parseNoteText("C4 ".repeat(200)).length, 96);
});

test(".mid import keeps the opening tempo when the song slows down at the end", () => {
  const { bpm } = app.parseMidiFile(smf([tempo(0, 500000), on(0, 60), on(480, 62), tempo(240, 1000000), on(240, 64)]));
  assert.equal(bpm, 120);
});

test(".mid import: a note shorter than a sixteenth becomes an eighth, not a quarter", () => {
  const { notes } = app.parseMidiFile(smf([on(0, 60), on(80, 62), on(80, 64), on(480, 65)]));
  assert.deepEqual(notes.map((n) => n.dur), [1, 1, 2, 2]);
});

test("a recording survives the trip through .mid", () => {
  const rec = [{ dt_ms: 0, note: 60, vel: 90 }, { dt_ms: 500, note: 60, vel: 0 }, { dt_ms: 0, note: 64, vel: 90 }, { dt_ms: 1000, note: 64, vel: 0 }];
  assert.deepEqual(app.parseMidiFile(app.buildMidiFileFromRec(rec, 4).buffer), { bpm: 120, notes: [{ note: 60, dur: 2 }, { note: 64, dur: 2 }] });
});

test("BLE MIDI: running status, realtime inside, SysEx over two packets", () => {
  const got = [];
  const decode = app.createBleDecoder((m) => got.push([...m]));
  const pkt = (...b) => decode(new DataView(Uint8Array.from(b).buffer));
  pkt(0x80, 0x80, 0x90, 60, 100, 0x81, 62, 100, 0x82, 0xf8, 0x83, 0x80, 60, 0);
  pkt(0x80, 0x80, 0xf0, 0x7d, 0x4c);
  pkt(0x80, 0x4b, 0x01, 0x81, 0xf7);
  assert.deepEqual(got, [[0x90, 60, 100], [0x90, 62, 100], [0xf8], [0x80, 60, 0], [0xf0, 0x7d, 0x4c, 0x4b, 0x01, 0xf7]]);
});

// The whole page, once, with a USB FM-1 (its name unknown to the page) on it
app.attach({ node: { port: { postMessage() {} } } });
const byId = (id) => created.find((e) => e.id === id);
const usb = [];
const port = (name) => ({ id: name, name, state: "connected", send: (m) => usb.push([...m]) });
const access = { inputs: new Map([["i", port("USB-MIDI")]]), outputs: new Map([["o", port("USB-MIDI")]]) };
Object.defineProperty(globalThis, "navigator", { value: { requestMIDIAccess: async () => access }, configurable: true });
await app.enableMultiUsbMidi(() => {});
const fromFm1 = (...b) => app.handleIncomingMidi("usb-in:USB-MIDI", "FM-1", true, Uint8Array.from(b));

test("the falling notes follow the FM-1", () => {
  const card = byId("lk-fall-card"), api = app.falling();
  const song = card.querySelector("#lk-fall-song"), play = card.querySelector("#lk-fall-play");
  api.onHardwareSync(24, 1);                     // Rain Rain: G4 E4 G4 G4 E4 ..
  assert.equal(song.value, "1");
  api.onHardwareSync(27, 1);
  api.onHardwareSync(28, 1);
  assert.equal(goldNote(), 64);                  // Learn: the step is the key to press
  api.onHardwareSync(27, 2);
  api.onHardwareSync(28, 1);
  assert.equal(goldNote(), 67);                  // Demo: the step before is the one sounding
  api.onHardwareSync(27, 0);

  api.onHardwareSync(24, 38);                    // My Song 1: no notes of it here, so nothing to show
  api.onHardwareSync(27, 1);
  assert.equal(play.textContent, "Play");
  api.onHardwareSync(27, 0);

  api.loadCustom("Mine", 100, [{ note: 60, dur: 2 }], 5);
  api.onHardwareSync(24, 0);
  assert.equal(song.value, "0");
  api.onHardwareSync(24, 22 + 5);                // Custom Slot 6
  assert.equal(song.value, "22");
  api.onHardwareSync(27, 1);
  assert.equal(play.textContent, "Stop");
  api.onHardwareSync(27, 0);
});

test("a USB device marked as an FM-1 by hand gets what an FM-1 gets", async () => {
  const tag = created.findLast((e) => e.className === "lk-tag");
  assert.equal(tag.textContent, "MIDI");
  tag.fire("click");
  assert.equal([...app.usbOutputs.values()][0].isFm1, true);
  access.onstatechange();                        // another device plugged in: the choice stays
  assert.equal([...app.usbOutputs.values()][0].isFm1, true);
});

test("a key let go in the emulator is let go on the FM-1, even right after it spoke", () => {
  usb.length = 0;
  midi.fromEmulator(0x90, 60, 100);
  fromFm1(0xbf, 28, 1);                          // its answer to a right note: the next step
  midi.fromEmulator(0x80, 60, 0);
  midi.fromEmulator(0x90, 62, 100);
  fromFm1(0x90, 72, 100);
  midi.fromEmulator(0x80, 62, 0);
  assert.deepEqual(usb, [[0x90, 60, 100], [0x80, 60, 0], [0x90, 62, 100], [0x80, 62, 0]]);
});

test("upload: every icon, the first one too", () => {
  const comp = byId("lk-comp-card");
  Object.entries({ title: "Bun", slot: "3", icon: "0", bpm: "100", notes: "C4 D4:4" })
    .forEach(([k, v]) => { comp.querySelector("#lk-c-" + k).value = v; });
  midi.sent.length = 0;
  comp.querySelector("#lk-c-emu").fire("click");
  const [m] = midi.sent;
  assert.deepEqual(m.slice(0, 8), [0xf0, 0x7d, 0x4c, 0x4b, 0x02, 3, 50, 0]);
  assert.equal(String.fromCharCode(...m.slice(8, 24)), "Bun".padEnd(16));
  assert.deepEqual(m.slice(24), [2, 60, 2, 62, 4, 0xf7]);
});

test("a recording fetched from the emulator is not offered as the USB FM-1's, nor after a refresh", () => {
  const refresh = byId("lk-rec-card").querySelector("#lk-r-refresh");
  const fetched = () => fromFm1(0xf0, 0x7d, 0x4c, 0x4b, 0x04, 0, 0, 1, 0, 0, 0, 0, 60, 100, 0xf7);
  fetched();
  assert.equal(app.recBuffers[0].complete.length, 1);
  app.ui().recTarget.value = "usb";
  app.ui().recTarget.fire("change");
  assert.equal(app.recBuffers[0].complete, null);
  fetched();
  refresh.fire("click");
  assert.equal(app.recBuffers[0].complete, null);
});
