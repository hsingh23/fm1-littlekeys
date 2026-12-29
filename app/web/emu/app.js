// SPDX-License-Identifier: MPL-2.0
// Little Keys v2.0 Online Companion App (app/web/emu/app.js -> bundled as app_own.js by fm1-base):
// - Synthesia-style Falling Notes visualizer synced to emulator, Bluetooth/USB FM-1, and Xkey
// - Custom Song Composer & .mid File Uploader (16 flash slots via SysEx F0 7D 4C 4B 02 ... F7)
// - Two-way Recording Exporter (.mid & .wav download) & Star Progress Dashboard (SysEx 0x01/0x04/0x05)
// - Direct Web Bluetooth MIDI + Multi-USB Web MIDI + Ch 16 FM-1 panel sync + Xkey pass-through

import { toDevice, fromDevice } from "./parts/midi.js";

const BLE_MIDI_SERVICE = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
const BLE_MIDI_CHAR = "7772e5db-3868-4112-a1a9-f2669d106bf3";
const FM1_NAME_RE = /fm-?1|m-?vave|little\s*keys|sinco|6snowflake|felucca/i;
const CTL_CH = 15; // MIDI Ch 16 (0-indexed): FM-1 panel buttons (Note 0..13) & encoders (CC 16..22, CC 7 Master)

const BTN_NAMES = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"];
const ENC_NAMES = ["SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"];
const NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];
const STICKER_HEX = [
  "#ff4848", "#dc6e3c", "#ff9830", "#f0b932", "#ffe036", "#48da70",
  "#38c8b0", "#44b2ff", "#6e82ff", "#b26cff", "#e16eeb", "#ff76c4"
];
const ICON_NAMES = [
  "Hot Cross Bun", "Rain Cloud", "Lamb", "Shark", "Mouse", "Star", "ABC", "Bell",
  "Bridge", "Boat", "Music Note", "Barn", "Bus", "Spider", "Moon", "Smile",
  "Cake", "Heart", "Black Keys", "Mic"
];

// The 22 songs of app/songs.h, note for note: the FM-1 sends only a song and a step number (tests/unit/app.test.mjs compares them)
const BUILTIN_SONGS = [
  { title: "Hot Cross Buns", bpm: 96, seq: "E4 D4 C4:4 E4 D4 C4:4 C4:1 C4:1 C4:1 C4:1 D4:1 D4:1 D4:1 D4:1 E4 D4 C4:4" },
  { title: "Rain Rain Go Away", bpm: 100, seq: "G4 E4 G4:1 G4:1 E4 G4:1 G4:1 E4:1 A4:1 G4:1 G4:1 E4 F4:1 F4:1 D4 F4:1 F4:1 D4 G4:1 G4:1 E4:1 D4:1 C4:4" },
  { title: "Mary Had a Lamb", bpm: 104, seq: "E4 D4 C4 D4 E4 E4 E4:4 D4 D4 D4:4 E4 G4 G4:4 E4 D4 C4 D4 E4 E4 E4 E4 D4 D4 E4 D4 C4:6" },
  { title: "Baby Shark", bpm: 112, seq: "C4 D4 F4:1 F4:1 F4:1 F4:1 F4:1 F4:1 C4:1 D4:1 F4:1 F4:1 F4:1 F4:1 F4:1 F4:1 C4:1 D4:1 F4:1 F4:1 F4:1 F4:1 F4:1 F4:1 F4 F4 E4:4" },
  { title: "Three Blind Mice", bpm: 100, seq: "E4 D4 C4:4 E4 D4 C4:4 G4 F4:1 F4:1 E4:4 G4 F4:1 F4:1 E4:4" },
  { title: "Twinkle Twinkle", bpm: 96, seq: "C4 C4 G4 G4 A4 A4 G4:4 F4 F4 E4 E4 D4 D4 C4:4 G4 G4 F4 F4 E4 E4 D4:4 G4 G4 F4 F4 E4 E4 D4:4 C4 C4 G4 G4 A4 A4 G4:4 F4 F4 E4 E4 D4 D4 C4:4" },
  { title: "ABC Song", bpm: 96, seq: "C4 C4 G4 G4 A4 A4 G4:4 F4 F4 E4 E4 D4:1 D4:1 D4:1 D4:1 C4:4 G4 G4 F4:4 E4 E4 D4:4 G4 G4 F4:4 E4 E4 D4:4 C4 C4 G4 G4 A4 A4 G4:4 F4 F4 E4 E4 D4 D4 C4:4" },
  { title: "Baa Baa Blk Sheep", bpm: 96, seq: "C4 C4 G4 G4 A4:1 A4:1 A4:1 A4:1 G4:4 F4 F4 E4 E4 D4 D4 C4:4" },
  { title: "Jingle Bells", bpm: 112, seq: "E4 E4 E4:4 E4 E4 E4:4 E4 G4 C4:3 D4:1 E4:6 F4 F4 F4:3 F4:1 F4 E4 E4 E4:1 E4:1 E4 D4 D4 E4 D4:4 G4:4 E4 E4 E4:4 E4 E4 E4:4 E4 G4 C4:3 D4:1 E4:6 F4 F4 F4:3 F4:1 F4 E4 E4 E4:1 E4:1 G4 G4 F4 D4 C4:6" },
  { title: "London Bridge", bpm: 108, seq: "G4:3 A4:1 G4 F4 E4 F4 G4:4 D4 E4 F4:4 E4 F4 G4:4 G4:3 A4:1 G4 F4 E4 F4 G4:4 D4:4 G4:4 E4 C4:4" },
  { title: "Row Row Your Boat", bpm: 96, seq: "C4:3 C4:3 C4 D4:1 E4:3 E4 D4:1 E4 F4:1 G4:6 C5:1 C5:1 C5:1 G4:1 G4:1 G4:1 E4:1 E4:1 E4:1 C4:1 C4:1 C4:1 G4 F4:1 E4 D4:1 C4:6" },
  { title: "Ode to Joy", bpm: 104, seq: "E4 E4 F4 G4 G4 F4 E4 D4 C4 C4 D4 E4 E4:3 D4:1 D4:4 E4 E4 F4 G4 G4 F4 E4 D4 C4 C4 D4 E4 D4:3 C4:1 C4:4" },
  { title: "Old MacDonald", bpm: 108, seq: "C4 C4 C4 G3 A3 A3 G3:4 E4 E4 D4 D4 C4:6 G3 C4 C4 C4 G3 A3 A3 G3:4 E4 E4 D4 D4 C4:6" },
  { title: "Wheels on the Bus", bpm: 112, seq: "G3 C4 C4:1 C4:1 C4 E4 G4 E4 C4:4 D4 B3 G3:4 C4 E4 G4 E4 C4:4 G3 C4 C4:1 C4:1 C4 E4 G4 E4 C4:4 D4 G3 G3 C4:6" },
  { title: "Itsy Bitsy Spider", bpm: 100, seq: "G3:1 C4 C4:1 C4 D4:1 E4:3 E4 E4:1 D4 C4:1 D4 E4:1 C4:4 E4 E4:1 F4 G4:3 G4 F4:1 E4 F4:1 G4 E4:4 C4 C4:1 D4 E4:3 E4 D4:1 C4 D4:1 E4 C4:4 G3:1 G3:1 C4 C4:1 C4 D4:1 E4:3 E4 E4:1 D4 C4:1 D4 E4:1 C4:4" },
  { title: "Are You Sleeping", bpm: 104, seq: "C4 D4 E4 C4 C4 D4 E4 C4 E4 F4 G4:4 E4 F4 G4:4 G4:1 A4:1 G4:1 F4:1 E4 C4 G4:1 A4:1 G4:1 F4:1 E4 C4 C4 G3 C4:4 C4 G3 C4:4" },
  { title: "If You're Happy", bpm: 112, seq: "G3:1 G3:1 C4 C4 C4 C4 C4 B3 C4 D4:4 G3:1 G3:1 D4 D4 D4 D4 D4 C4 D4 E4:4 E4:1 E4:1 F4 F4 F4 A4 A4 F4 F4 E4 E4 D4 D4 C4:4" },
  { title: "Happy Birthday", bpm: 96, seq: "G3:1 G3:1 A3 G3 C4 B3:4 G3:1 G3:1 A3 G3 D4 C4:4 G3:1 G3:1 G4 E4 C4 B3 A3:4 F4:1 F4:1 E4 C4 D4 C4:4" },
  { title: "Head & Shoulders", bpm: 104, seq: "C4 C4:1 D4:1 E4 C4 E4 D4:4 C4 C4:1 D4:1 E4 C4 D4:4 C4 C4:1 D4:1 E4 C4 F4 E4 D4 G3 A3 B3 C4:4" },
  { title: "Ring Around Rosie", bpm: 108, seq: "G4 G4 E4 A4 G4:4 E4:4 F4 G4 E4 A4 G4:4 E4:4 G4 E4 G4 E4 G4 E4 C4:4" },
  { title: "Mary (Black Keys)", bpm: 100, seq: "A#4 G#4 F#4 G#4 A#4 A#4 A#4:4 G#4 G#4 G#4:4 A#4 C#5 C#5:4 A#4 G#4 F#4 G#4 A#4 A#4 A#4 A#4 G#4 G#4 A#4 G#4 F#4:6" },
  { title: "Old Mac (Black)", bpm: 104, seq: "F#4 F#4 F#4 C#4 D#4 D#4 C#4:4 A#4 A#4 G#4 G#4 F#4:6" },
];

const COMPOSER_TEMPLATES = {
  "Star Wars": { title: "Star Wars", bpm: 108, icon: 5, text: "C4:4 G4:4 F4:1 E4:1 D4:1 C5:4 G4:2 F4:1 E4:1 D4:1 C5:4 G4:2 F4:1 E4:1 F4:1 D4:4" },
  "Baby Bumblebee": { title: "Bumblebee", bpm: 104, icon: 15, text: "G3:1 C4 C4 E4 G4:4 A4 G4 E4 C4:4 D4 D4 D4 E4 D4:4 C4:6" },
  "Pop Goes Weasel": { title: "Pop Weasel", bpm: 112, icon: 10, text: "C4:2 C4:1 D4:2 D4:1 E4:1 G4:1 E4:1 C4:3 G3:1 C4:2 C4:1 D4:2 F4:1 E4:3 C4:3 G3:1 C4:2 C4:1 D4:2 D4:1 E4:1 G4:1 E4:1 C4:3 A4:3 D4:2 F4:1 E4:3 C4:3" },
};

function parseNoteToken(tok) {
  const m = tok.trim().match(/^([A-Ga-g])([#b]?)(-?\d)(?::(\d+))?$/);
  if (!m) return null;
  const baseMap = { C: 0, D: 2, E: 4, F: 5, G: 7, A: 9, B: 11 };
  let semi = baseMap[m[1].toUpperCase()];
  if (m[2] === "#") semi += 1;
  else if (m[2] === "b") semi -= 1;
  let midi = (parseInt(m[3], 10) + 1) * 12 + semi;
  while (midi < 53) midi += 12;
  while (midi > 79) midi -= 12;
  const dur = Math.max(1, Math.min(8, m[4] ? parseInt(m[4], 10) : 2));
  return { note: midi, dur };
}

function parseNoteText(str) {
  const tokens = String(str || "").replace(/[|,;]/g, " ").split(/\s+/).filter(Boolean);
  const out = [];
  for (const t of tokens) {
    const p = parseNoteToken(t);
    if (p) out.push(p);
    if (out.length >= 96) break;
  }
  return out;
}

// Minimal Standard MIDI File (.mid) parser: extracts melody Note-On events -> FM-1 F3..G5
function parseMidiFile(buf) {
  const v = new DataView(buf);
  const u8 = new Uint8Array(buf);
  if (u8.length < 14 || String.fromCharCode(...u8.slice(0, 4)) !== "MThd") {
    throw new Error("Not a valid .mid file");
  }
  const nTracks = v.getUint16(10);
  const ppq = v.getUint16(12) || 480;
  let pos = 8 + v.getUint32(4);
  let tempoUs = 0;
  const allNotes = [];

  for (let tr = 0; tr < nTracks && pos + 8 <= u8.length; tr++) {
    const id = String.fromCharCode(...u8.slice(pos, pos + 4));
    const len = v.getUint32(pos + 4);
    pos += 8;
    const end = Math.min(u8.length, pos + len);
    if (id !== "MTrk") { pos = end; continue; }
    let tick = 0, running = 0;
    const trNotes = [];
    while (pos < end) {
      let delta = 0, b = 0;
      do { b = u8[pos++]; delta = (delta << 7) | (b & 0x7f); } while ((b & 0x80) && pos < end);
      tick += delta;
      if (pos >= end) break;
      let st = u8[pos];
      if (st & 0x80) { pos++; if (st < 0xf0) running = st; }
      else st = running;
      if (st === 0xff && pos < end) {
        const meta = u8[pos++];
        let ml = 0;
        do { b = u8[pos++]; ml = (ml << 7) | (b & 0x7f); } while ((b & 0x80) && pos < end);
        if (meta === 0x51 && ml === 3 && pos + 3 <= end && !tempoUs) {   // the opening tempo, not a closing ritardando
          tempoUs = (u8[pos] << 16) | (u8[pos + 1] << 8) | u8[pos + 2];
        }
        pos += ml;
      } else if (st === 0xf0 || st === 0xf7) {
        let sl = 0;
        do { b = u8[pos++]; sl = (sl << 7) | (b & 0x7f); } while ((b & 0x80) && pos < end);
        pos += sl;
      } else {
        const hi = st & 0xf0;
        const ch = st & 0x0f;
        const d1 = u8[pos++] || 0;
        const d2 = (hi === 0xc0 || hi === 0xd0) ? 0 : (u8[pos++] || 0);
        if (hi === 0x90 && d2 > 0 && ch !== 9) {
          trNotes.push({ tick, note: d1 });
        }
      }
    }
    if (trNotes.length > allNotes.length) {
      allNotes.length = 0;
      allNotes.push(...trNotes);
    }
    pos = end;
  }
  if (!allNotes.length) throw new Error("No melody notes found in .mid");
  allNotes.sort((a, b) => a.tick - b.tick);
  // Deduplicate simultaneous chord notes: keep highest melody note per tick cluster
  const melody = [];
  for (const n of allNotes) {
    if (melody.length && Math.abs(n.tick - melody[melody.length - 1].tick) < ppq / 8) {
      if (n.note > melody[melody.length - 1].note) melody[melody.length - 1].note = n.note;
    } else {
      melody.push({ ...n });
    }
  }
  const bpm = Math.max(50, Math.min(160, Math.round(60000000 / (tempoUs || 500000))));
  const out = [];
  const eighthTicks = ppq / 2;
  for (let i = 0; i < melody.length && out.length < 96; i++) {
    let midi = melody[i].note;
    while (midi < 53) midi += 12;
    while (midi > 79) midi -= 12;
    const dt = (i + 1 < melody.length) ? (melody[i + 1].tick - melody[i].tick) : ppq;
    const dur = Math.max(1, Math.min(8, Math.round(dt / eighthTicks)));
    out.push({ note: midi, dur });
  }
  return { bpm, notes: out };
}

function noteToName(n) {
  return `${NOTE_NAMES[n % 12]}${Math.floor(n / 12) - 1}`;
}

function buildMidiFileFromRec(events, gmProg = 0) {
  const vlq = (v) => {
    const out = [v & 0x7f];
    v >>= 7;
    while (v > 0) { out.unshift((v & 0x7f) | 0x80); v >>= 7; }
    return out;
  };
  const trk = [
    0x00, 0xff, 0x51, 0x03, 0x07, 0xa1, 0x20, // 120 BPM (500ms/quarter -> 480 ticks = 500ms -> ~1 tick/ms)
    0x00, 0xc0, gmProg & 0x7f,
  ];
  for (const ev of events) {
    const ticks = Math.max(0, Math.round((ev.dt_ms * 480) / 500));
    trk.push(...vlq(ticks));
    if (ev.vel > 0) trk.push(0x90, ev.note & 0x7f, ev.vel & 0x7f);
    else trk.push(0x80, ev.note & 0x7f, 0x00);
  }
  trk.push(0x00, 0xff, 0x2f, 0x00);
  const hdr = [
    0x4d, 0x54, 0x68, 0x64, 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xe0, // MThd type 0, 480 ppq
    0x4d, 0x54, 0x72, 0x6b,
    (trk.length >>> 24) & 0xff, (trk.length >>> 16) & 0xff, (trk.length >>> 8) & 0xff, trk.length & 0xff,
  ];
  return new Uint8Array([...hdr, ...trk]);
}

// Offline warm-piano WAV renderer (44.1 kHz 16-bit mono PCM) for instant sharing
function buildWavFromRec(events) {
  const sr = 44100;
  let tMs = 0;
  const spans = [];
  const open = new Map();
  for (const ev of events) {
    tMs += ev.dt_ms;
    if (ev.vel > 0) {
      open.set(ev.note, { note: ev.note, vel: ev.vel, startMs: tMs, endMs: tMs + 600 });
    } else if (open.has(ev.note)) {
      const s = open.get(ev.note);
      s.endMs = Math.max(s.startMs + 80, tMs + 450); // include warm default sustain tail
      spans.push(s);
      open.delete(ev.note);
    }
  }
  for (const s of open.values()) spans.push(s);
  const totalSec = Math.min(120, Math.max(1, (tMs + 1200) / 1000));
  const nFrames = Math.floor(totalSec * sr);
  const mix = new Float32Array(nFrames);
  for (const s of spans) {
    const freq = 440 * Math.pow(2, (s.note - 69) / 12);
    const amp = (s.vel / 127) * 0.28;
    const i0 = Math.floor((s.startMs / 1000) * sr);
    const i1 = Math.min(nFrames, Math.floor((s.endMs / 1000) * sr));
    const len = i1 - i0;
    for (let i = 0; i < len; i++) {
      const t = i / sr;
      const env = Math.min(1, i / 180) * Math.exp(-t * 3.1) * (i > len - 900 ? (len - i) / 900 : 1);
      const w = Math.sin(2 * Math.PI * freq * t)
              + 0.45 * Math.sin(4 * Math.PI * freq * t) * Math.exp(-t * 2.5)
              + 0.18 * Math.sin(6 * Math.PI * freq * t) * Math.exp(-t * 4.5);
      mix[i0 + i] += amp * env * w;
    }
  }
  const buf = new ArrayBuffer(44 + nFrames * 2);
  const dv = new DataView(buf);
  const wrStr = (o, s) => { for (let i = 0; i < s.length; i++) dv.setUint8(o + i, s.charCodeAt(i)); };
  wrStr(0, "RIFF"); dv.setUint32(4, 36 + nFrames * 2, true); wrStr(8, "WAVE");
  wrStr(12, "fmt "); dv.setUint32(16, 16, true); dv.setUint16(20, 1, true); dv.setUint16(22, 1, true);
  dv.setUint32(24, sr, true); dv.setUint32(28, sr * 2, true); dv.setUint16(32, 2, true); dv.setUint16(34, 16, true);
  wrStr(36, "data"); dv.setUint32(40, nFrames * 2, true);
  for (let i = 0; i < nFrames; i++) {
    const c = Math.max(-1, Math.min(1, mix[i]));
    dv.setInt16(44 + i * 2, Math.round(c * 32767), true);
  }
  return new Uint8Array(buf);
}

function downloadBlob(bytes, filename, mime) {
  const url = URL.createObjectURL(new Blob([bytes], { type: mime }));
  const a = document.createElement("a");
  a.href = url;
  a.download = filename;
  document.body.appendChild(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function msgLen(status) {
  if (status >= 0xf8 || status === 0xf6) return 1;
  if (status === 0xf1 || status === 0xf3) return 2;
  if (status === 0xf2) return 3;
  const hi = status & 0xf0;
  if (hi === 0xc0 || hi === 0xd0) return 2;
  if (hi >= 0x80 && hi <= 0xe0) return 3;
  return 1;
}

// RFC / Apple BLE MIDI packet decoder (handles header + timestamp bytes + running status + SysEx)
function createBleDecoder(onMsg) {
  let running = 0;
  let inSysex = false;
  let sysex = [];
  let cur = [];

  return function decode(dataView) {
    const len = dataView.byteLength;
    if (len < 2) return;
    let i = 1;
    while (i < len) {
      const b = dataView.getUint8(i++);
      if (inSysex) {
        if (b & 0x80) {
          if (i < len) {
            const nxt = dataView.getUint8(i);
            if (nxt === 0xf7) {
              i++;
              sysex.push(0xf7);
              onMsg(Uint8Array.from(sysex));
              sysex = [];
              inSysex = false;
              continue;
            }
            if (nxt >= 0xf8) {
              i++;
              onMsg(Uint8Array.of(nxt));
              continue;
            }
          }
          inSysex = false;
          sysex = [];
        } else {
          sysex.push(b);
          continue;
        }
      }
      if (b & 0x80) {
        if (i >= len) break;
        const next = dataView.getUint8(i);
        if (next & 0x80) {
          i++;
          if (next === 0xf0) { inSysex = true; sysex = [0xf0]; running = 0; cur = []; continue; }
          if (next >= 0xf8) { onMsg(Uint8Array.of(next)); continue; }
          if (next === 0xf7) continue;
          running = next < 0xf0 ? next : 0;
          cur = [next];
          if (msgLen(next) === 1) { onMsg(Uint8Array.from(cur)); cur = []; }
        } else if (running) {
          i++;
          cur = [running, next];
          if (cur.length >= msgLen(running)) { onMsg(Uint8Array.from(cur)); cur = []; }
        }
      } else {
        if (!cur.length && running) cur = [running];
        if (!cur.length) continue;
        cur.push(b);
        if (cur.length >= msgLen(cur[0])) { onMsg(Uint8Array.from(cur)); cur = []; }
      }
    }
  };
}

function encodeBleMidi(msg) {
  const t = Math.floor(performance.now()) & 0x1fff;
  const out = new Uint8Array(2 + msg.length);
  out[0] = 0x80 | ((t >> 7) & 0x3f);
  out[1] = 0x80 | (t & 0x7f);
  out.set(msg, 2);
  return out;
}

function formatMidiActivity(msg) {
  if (!msg || !msg.length) return "";
  const st = msg[0];
  const hi = st & 0xf0;
  const ch = (st & 0x0f) + 1;
  const d1 = msg[1] || 0;
  const d2 = msg[2] || 0;
  if (ch === 16) {
    if (hi === 0x90 && d2 > 0 && d1 < BTN_NAMES.length) return `FM-1 BTN ${BTN_NAMES[d1]}`;
    if (hi === 0xb0 && d1 >= 16 && d1 < 16 + ENC_NAMES.length) {
      const d = d2 - 64;
      return `FM-1 ${ENC_NAMES[d1 - 16]} ${d > 0 ? "+" + d : d}`;
    }
    if (hi === 0xb0 && d1 === 7) return `FM-1 MASTER ${Math.round((d2 * 100) / 127)}%`;
  }
  if (hi === 0x90 && d2 > 0) return `Note ${noteToName(d1)} (ch${ch})`;
  if (hi === 0xb0 && d1 === 64) return `Sustain ${d2 >= 64 ? "ON" : "OFF"}`;
  if (hi === 0xc0) return `Voice #${d1 + 1}`;
  return "";
}

function injectStyles() {
  if (document.getElementById("lk-midi-css")) return;
  const st = document.createElement("style");
  st.id = "lk-midi-css";
  st.textContent = `
/* High-contrast FM-1 panel keys & buttons for instant readability */
:root {
  --panel-lit: #ffbe0b;
  --panel-lit-ink: #111318;
  --panel-lit-white: #ffd000;
  --panel-lit-black: #ffaa00;
  --panel-dim: #464e5e;
  --panel-dim-white: #38bdf8;
  --panel-dim-black: #0284c7;
}
#panel .keyface.white { fill: #f7f8fa; stroke: #181c24; stroke-width: 2; }
#panel .keyface.black { fill: #171a22; stroke: #404859; stroke-width: 1.8; }
#panel .dim .keyface.white { fill: #38bdf8 !important; stroke: #0284c7 !important; stroke-width: 2.5 !important; opacity: 1 !important; }
#panel .dim .keyface.black { fill: #0ea5e9 !important; stroke: #7dd3fc !important; stroke-width: 2.5 !important; opacity: 1 !important; }
#panel .lit .keyface.white { fill: #ffd000 !important; stroke: #ff6b00 !important; stroke-width: 4 !important; filter: drop-shadow(0 0 6px rgba(255, 208, 0, .85)); }
#panel .lit .keyface.black { fill: #ffae00 !important; stroke: #fff3b0 !important; stroke-width: 3.5 !important; filter: drop-shadow(0 0 6px rgba(255, 174, 0, .9)); }
#panel .held .keyface.white { fill: #00e676 !important; stroke: #ffffff !important; stroke-width: 4.5 !important; filter: drop-shadow(0 0 8px rgba(0, 230, 118, .95)); }
#panel .held .keyface.black { fill: #00c853 !important; stroke: #ffffff !important; stroke-width: 4 !important; filter: drop-shadow(0 0 8px rgba(0, 230, 118, .95)); }
#panel .latched .keyface { stroke: #c084fc !important; stroke-width: 4.5 !important; }
#panel .lit .btnface { fill: #ffbe0b !important; stroke: #fff3b0 !important; stroke-width: 2.5 !important; filter: drop-shadow(0 0 5px rgba(255, 190, 11, .75)); }
#panel .lit text.btn { fill: #111318 !important; font-weight: 800; }
#panel .held .btnface { fill: #00e676 !important; stroke: #ffffff !important; stroke-width: 3 !important; }
#panel .held text.btn { fill: #0b1610 !important; }
#panel .dim .btnface { fill: #363c48 !important; opacity: 1 !important; }
.lk-legend { display: flex; flex-wrap: wrap; gap: .6rem 1.2rem; align-items: center; margin: .55rem 0 .2rem; font-size: .88rem; color: var(--muted); }
.lk-swatch { display: inline-flex; align-items: center; gap: .4rem; font-weight: 600; color: var(--ink); }
.lk-sw { width: 14px; height: 14px; border-radius: 4px; display: inline-block; border: 1.5px solid rgba(0,0,0,.35); }
.lk-panel, .lk-guide { margin: 1.1rem 0 0; padding: 1rem 1.2rem; background: var(--card); border: 1px solid var(--rule); border-radius: 14px; }
.lk-panel h2, .lk-guide summary { font: 700 1.08rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0 0 .5rem; display: flex; align-items: center; gap: .6rem; flex-wrap: wrap; }
.lk-guide summary { cursor: pointer; margin: 0; }
.lk-guide[open] summary { margin-bottom: .65rem; }
.lk-row { display: flex; flex-wrap: wrap; gap: .55rem .8rem; align-items: center; margin: .45rem 0; }
.lk-btn { font: 600 .9rem inherit; color: var(--ink); background: var(--ground); border: 1px solid var(--muted); border-radius: 8px; padding: .35em .8em; cursor: pointer; min-height: 2.15em; }
.lk-btn.primary { background: var(--accent); color: #fffaf1; border-color: transparent; }
.lk-btn.teal { background: #0d9488; color: #fff; border-color: transparent; }
.lk-btn:disabled { opacity: .5; cursor: not-allowed; }
.lk-input, .lk-select, .lk-textarea { font: 500 .9rem inherit; color: var(--ink); background: var(--ground); border: 1px solid var(--rule); border-radius: 8px; padding: .35em .6em; }
.lk-textarea { width: 100%; min-height: 4.2rem; font-family: ui-monospace, SFMono-Regular, Menlo, monospace; resize: vertical; box-sizing: border-box; }
.lk-chips { display: flex; flex-wrap: wrap; gap: .45rem; margin: .5rem 0; }
.lk-chip { display: inline-flex; align-items: center; gap: .45rem; padding: .28em .65em; border-radius: 999px; background: var(--ground); border: 1px solid var(--rule); font-size: .88rem; }
.lk-chip.fm1 { border-color: var(--teal); }
.lk-dot { width: 8px; height: 8px; border-radius: 50%; background: var(--teal); display: inline-block; }
.lk-chip button { border: 0; background: transparent; color: var(--muted); cursor: pointer; font: 700 .85rem inherit; padding: 0 .2em; }
.lk-chip button:hover { color: var(--bad); }
.lk-tag { font-size: .78rem; font-weight: 700; padding: .1em .45em; border-radius: 5px; background: var(--rule); color: var(--ink); cursor: pointer; }
.lk-chip.fm1 .lk-tag { background: var(--teal); color: #0e1d1b; }
.lk-act { font-size: .85rem; color: var(--teal); font-weight: 600; margin-left: auto; min-height: 1.2em; }
.lk-note { font-size: .87rem; color: var(--muted); margin: .35rem 0 0; }
.lk-opts { display: flex; flex-wrap: wrap; gap: .45rem 1.2rem; align-items: center; font-size: .9rem; margin: .5rem 0; }
.lk-opts label { display: inline-flex; align-items: center; gap: .4rem; cursor: pointer; }
.lk-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(15rem, 1fr)); gap: .8rem 1.4rem; margin-top: .5rem; font-size: .92rem; }
.lk-grid h3 { font: 700 .98rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0 0 .25rem; color: var(--accent); }
.lk-grid ul { margin: 0; padding-left: 1.15rem; }
.lk-grid li { margin-bottom: .2rem; }
.lk-nav { display: flex; flex-wrap: wrap; gap: .8rem; align-items: center; font-size: .92rem; }
.lk-fall-card { margin: .6rem 0 .8rem; padding: .8rem 1rem; background: #101521; color: #f1f5f9; border: 1px solid #28344c; border-radius: 14px; }
.lk-fall-card .lk-btn, .lk-fall-card .lk-select { background: #1a2335; color: #f8fafc; border-color: #3a4a6b; }
.lk-fall-card .lk-btn.primary { background: #f59e0b; color: #111827; border-color: transparent; }
.lk-fall-canvas { width: 100%; height: 210px; display: block; border-radius: 10px; background: #0a0e17; margin-top: .5rem; cursor: pointer; }
.lk-rec-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(13rem, 1fr)); gap: .6rem; margin-top: .55rem; }
.lk-rec-slot { padding: .65rem .8rem; background: var(--ground); border: 1px solid var(--rule); border-radius: 10px; display: flex; flex-direction: column; gap: .4rem; }
.lk-stars-row { display: flex; flex-wrap: wrap; gap: .45rem; margin-top: .5rem; }
.lk-star-pill { padding: .22rem .55rem; border-radius: 8px; background: var(--ground); border: 1px solid var(--rule); font-size: .82rem; }
`;
  document.head.appendChild(st);
}

// Persistent state for connected BLE & multi-USB MIDI devices + SysEx companions
const bleDevices = new Map();
const usbInputs = new Map();
const usbOutputs = new Map();
let webMidiAccess = null;
let emuNode = null;
let syncToFm1 = true;
let passExtToFm1 = true;
let legacyDawCompat = false;
let suppressOutUntil = 0;
let uiRefs = null;
let fallingApi = null;

// SysEx responses cache (from browser emulator or real USB FM-1)
const recBuffers = [new Map(), new Map(), new Map(), new Map()];
const recVoices = [0, 0, 0, 0];
let lastRecCounts = [0, 0, 0, 0];
let lastStars = { simonBest: 0, bestStreak: 0, songs: [] };

function setActivity(text) {
  if (!uiRefs || !text) return;
  uiRefs.activity.textContent = text;
}

function sendToBleDevice(entry, msg) {
  if (!entry || !entry.char || !msg || !msg.length) return;
  const hi = msg[0] & 0xf0;
  if (hi === 0xa0 || msg[0] === 0xf0 || msg[0] >= 0xf8) return; // drop poly-AT & SysEx on BLE
  const pkt = encodeBleMidi(msg);
  if (entry.queue.length > 32) entry.queue.shift();
  entry.queue.push(pkt);
  if (entry.sending) return;
  entry.sending = true;
  (async () => {
    while (entry.queue.length) {
      const next = entry.queue.shift();
      try {
        if (entry.char.writeValueWithoutResponse) await entry.char.writeValueWithoutResponse(next);
        else await entry.char.writeValue(next);
      } catch {
        if (!entry.device.gatt || !entry.device.gatt.connected) { entry.queue.length = 0; break; }
      }
    }
    entry.sending = false;
  })();
}

function sendToAllFm1(msg, excludeId = null) {
  for (const d of bleDevices.values()) {
    if (d.isFm1 && d.id !== excludeId) sendToBleDevice(d, msg);
  }
  for (const out of usbOutputs.values()) {
    if (out.isFm1 && out.id !== excludeId && out.port.state !== "disconnected") {
      try { out.port.send(msg); } catch { /* port gone */ }
    }
  }
}

function sendSysexToTarget(bytes, target) {
  if (target === "usb") {
    let sent = 0;
    for (const out of usbOutputs.values()) {
      if (out.isFm1 && out.port.state !== "disconnected") {
        try { out.port.send(bytes); sent++; } catch { /* sysex permission denied */ }
      }
    }
    return sent > 0;
  }
  toDevice(bytes);
  return true;
}

function handleLkSysex(msg) {
  if (msg.length < 6 || msg[0] !== 0xf0 || msg[1] !== 0x7d || msg[2] !== 0x4c || msg[3] !== 0x4b) return false;
  const cmd = msg[4];
  if (cmd === 0x01 && msg.length >= 16) {
    // PING reply
    lastRecCounts = [msg[9], msg[10], msg[11], msg[12]];
    const simonBest = msg[13];
    const totalStars = msg[14] | (msg[15] << 7);
    if (uiRefs && uiRefs.recStatus) {
      uiRefs.recStatus.textContent = `Connected! Total Stars: ${totalStars} | Simon Best: ${simonBest} | Recordings: [${lastRecCounts.join(", ")}]`;
    }
    renderRecSlots();
    return true;
  }
  if (cmd === 0x02 && msg.length >= 7) {
    if (uiRefs && uiRefs.compStatus) uiRefs.compStatus.textContent = `Uploaded to Custom Slot ${msg[5] + 1}! Scroll to the end of the song list or press PLAY.`;
    return true;
  }
  if (cmd === 0x03 && msg.length >= 7) {
    if (uiRefs && uiRefs.compStatus) uiRefs.compStatus.textContent = `Cleared Custom Slot ${msg[5] + 1}.`;
    return true;
  }
  if (cmd === 0x04 && msg.length >= 10) {
    const slot = msg[5];
    const chunk = msg[6];
    const nchunks = msg[7];
    recVoices[slot] = msg[8];
    const evs = [];
    for (let i = 9; i + 5 <= msg.length - 1; i += 5) {
      const dt = msg[i] | (msg[i + 1] << 7) | (msg[i + 2] << 14);
      evs.push({ dt_ms: dt, note: msg[i + 3], vel: msg[i + 4] });
    }
    recBuffers[slot].set(chunk, evs);
    if (recBuffers[slot].size >= nchunks) {
      const full = [];
      for (let c = 0; c < nchunks; c++) full.push(...(recBuffers[slot].get(c) || []));
      recBuffers[slot].complete = full;
      renderRecSlots();
      if (uiRefs && uiRefs.recStatus) {
        uiRefs.recStatus.textContent = `Fetched Slot ${slot + 1}: ${full.filter((e) => e.vel > 0).length} notes ready to download as .mid or .wav!`;
      }
    }
    return true;
  }
  if (cmd === 0x05 && msg.length >= 8) {
    lastStars.simonBest = msg[5];
    lastStars.bestStreak = msg[6];
    lastStars.songs = Array.from(msg.slice(7, msg.length - 1));
    renderStars();
    return true;
  }
  return false;
}

function handleIncomingMidi(sourceId, sourceName, isFm1, rawMsg) {
  if (!rawMsg || !rawMsg.length) return;
  const msg = rawMsg instanceof Uint8Array ? rawMsg : Uint8Array.from(rawMsg);
  const st = msg[0];
  if (st === 0xf8 || st === 0xfe) return;

  if (st === 0xf0) {
    handleLkSysex(msg);
    return;
  }

  const hi = st & 0xf0;
  const ch = st & 0x0f;
  const d1 = msg[1] || 0;
  const d2 = msg[2] || 0;

  // Ch 16 CC 24..28: Live state sync from physical FM-1 -> Online Falling Notes Visualizer!
  if (ch === CTL_CH && hi === 0xb0 && d1 >= 24 && d1 <= 28) {
    if (fallingApi) fallingApi.onHardwareSync(d1, d2);
    return;
  }

  if (isFm1) suppressOutUntil = performance.now() + 90;

  if (ch === CTL_CH) {
    if (hi === 0xb0 && d1 === 7 && emuNode) {
      const val = Math.round((d2 * 4096) / 127);
      emuNode.port.postMessage({ type: "master", value: val });
      setActivity(`${sourceName}: MASTER ${Math.round((d2 * 100) / 127)}%`);
      return;
    }
    toDevice(msg);
    const label = formatMidiActivity(msg);
    if (label) setActivity(`${sourceName}: ${label}`);
    return;
  }

  if (isFm1 && legacyDawCompat) {
    if (ch === 1 && (hi === 0x90 || hi === 0x80) && d1 < 14) {
      const map = [12, 13, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11];
      toDevice(Uint8Array.of((hi | CTL_CH), map[d1], d2));
      setActivity(`${sourceName}: BTN ${BTN_NAMES[map[d1]]}`);
      return;
    }
    if (ch === 0 && hi === 0xb0 && d1 >= 16 && d1 <= 22) {
      toDevice(Uint8Array.of(0xb0 | CTL_CH, d1, d2));
      setActivity(`${sourceName}: ${ENC_NAMES[d1 - 16]}`);
      return;
    }
  }

  if (hi === 0x90 || hi === 0x80 || (hi === 0xb0 && (d1 === 64 || d1 === 120 || d1 === 123)) || hi === 0xc0) {
    toDevice(msg);
    if (fallingApi) {
      if (hi === 0x90 && d2 > 0) fallingApi.onNote(d1, true);
      else if (hi === 0x80 || (hi === 0x90 && d2 === 0)) fallingApi.onNote(d1, false);
    }
    const label = formatMidiActivity(msg);
    if (label) setActivity(`${sourceName}: ${label}`);
    if (!isFm1 && passExtToFm1) sendToAllFm1(msg, sourceId);
  }
}

// --- Synthesia-Style Falling Notes Canvas ---
function buildFallingNotesUI(anchorEl) {
  const card = document.createElement("section");
  card.id = "lk-fall-card";
  card.className = "lk-fall-card";
  card.innerHTML = `
    <div class="lk-row" style="margin:0">
      <strong style="font:700 1.05rem 'Barlow Semi Condensed',sans-serif;color:#ffd000">Falling Notes Visualizer</strong>
      <select class="lk-select" id="lk-fall-song"></select>
      <select class="lk-select" id="lk-fall-mode">
        <option value="wait">Wait for My Key</option>
        <option value="auto">Auto-Play Demo</option>
      </select>
      <label style="font-size:.85rem;display:inline-flex;align-items:center;gap:.35rem">
        BPM <input type="range" id="lk-fall-bpm" min="50" max="160" value="96" style="width:76px">
        <span id="lk-fall-bpm-val">96</span>
      </label>
      <button type="button" class="lk-btn primary" id="lk-fall-play">Play</button>
      <button type="button" class="lk-btn" id="lk-fall-toggle">Hide</button>
    </div>
    <canvas id="lk-fall-canvas" class="lk-fall-canvas" width="810" height="210"></canvas>
  `;
  anchorEl.insertAdjacentElement("beforebegin", card);

  const songSel = card.querySelector("#lk-fall-song");
  const modeSel = card.querySelector("#lk-fall-mode");
  const bpmInp = card.querySelector("#lk-fall-bpm");
  const bpmVal = card.querySelector("#lk-fall-bpm-val");
  const playBtn = card.querySelector("#lk-fall-play");
  const toggleBtn = card.querySelector("#lk-fall-toggle");
  const canvas = card.querySelector("#lk-fall-canvas");
  const ctx = canvas.getContext("2d");

  const songs = BUILTIN_SONGS.map((s) => ({ title: s.title, bpm: s.bpm, notes: parseNoteText(s.seq) }));
  function rebuildSongSelect(pickIdx = 0) {
    songSel.replaceChildren();
    songs.forEach((s, i) => {
      const opt = document.createElement("option");
      opt.value = String(i);
      opt.textContent = `${i + 1}. ${s.title}`;
      songSel.appendChild(opt);
    });
    songSel.value = String(Math.min(pickIdx, songs.length - 1));
  }
  rebuildSongSelect(0);

  // Build key X-layout matching FM-1 27 keys (F3=53 .. G5=79)
  const W = canvas.width, H = canvas.height, KB_H = 54, HIT_Y = H - KB_H;
  const whiteNotes = [];
  for (let n = 53; n <= 79; n++) if (![1, 3, 6, 8, 10].includes(n % 12)) whiteNotes.push(n);
  const wkW = W / whiteNotes.length;
  const keyGeom = new Map();
  whiteNotes.forEach((n, idx) => {
    keyGeom.set(n, { x: idx * wkW, w: wkW, black: false });
  });
  for (let n = 53; n <= 79; n++) {
    if ([1, 3, 6, 8, 10].includes(n % 12)) {
      const left = keyGeom.get(n - 1);
      if (left) keyGeom.set(n, { x: left.x + wkW * 0.65, w: wkW * 0.66, black: true });
    }
  }

  let curSongIdx = 0;
  let timeline = [];
  let running = false;
  let pausedForKey = false;
  let songTimeMs = 0;
  let curStep = 0;
  let lastTs = 0;
  let hwKnown = true;    // the FM-1's song is one this page has the notes of
  let hwDemo = false;
  const heldNotes = new Set();

  function buildTimeline() {
    const s = songs[curSongIdx] || songs[0];
    const bpm = parseInt(bpmInp.value, 10) || s.bpm || 96;
    const eighthMs = 30000 / bpm;
    let t = 900; // 0.9s lead-in so first bar falls smoothly
    timeline = s.notes.map((n, idx) => {
      const durMs = n.dur * eighthMs;
      const item = { idx, note: n.note, start: t, end: t + durMs * 0.85, played: false };
      t += durMs;
      return item;
    });
    songTimeMs = 0;
    curStep = 0;
    pausedForKey = false;
  }
  buildTimeline();

  songSel.addEventListener("change", () => {
    curSongIdx = parseInt(songSel.value, 10) || 0;
    bpmInp.value = String(songs[curSongIdx].bpm || 96);
    bpmVal.textContent = bpmInp.value;
    buildTimeline();
  });
  bpmInp.addEventListener("input", () => {
    bpmVal.textContent = bpmInp.value;
    buildTimeline();
  });
  playBtn.addEventListener("click", () => {
    running = !running;
    if (running) {
      if (curStep >= timeline.length) buildTimeline();
      lastTs = performance.now();
      playBtn.textContent = "Stop";
    } else {
      playBtn.textContent = "Play";
      pausedForKey = false;
    }
  });
  toggleBtn.addEventListener("click", () => {
    canvas.hidden = !canvas.hidden;
    toggleBtn.textContent = canvas.hidden ? "Show" : "Hide";
  });

  // Clicking directly on the falling-notes bottom keyboard plays that note!
  canvas.addEventListener("pointerdown", (e) => {
    const rect = canvas.getBoundingClientRect();
    const cx = ((e.clientX - rect.left) / rect.width) * W;
    const cy = ((e.clientY - rect.top) / rect.height) * H;
    if (cy < HIT_Y) return;
    let hit = -1;
    for (const [n, g] of keyGeom.entries()) {
      if (g.black && cy < HIT_Y + KB_H * 0.62 && cx >= g.x && cx <= g.x + g.w) { hit = n; break; }
    }
    if (hit < 0) {
      for (const [n, g] of keyGeom.entries()) {
        if (!g.black && cx >= g.x && cx <= g.x + g.w) { hit = n; break; }
      }
    }
    if (hit >= 53 && hit <= 79) {
      toDevice(Uint8Array.of(0x90, hit, 110));
      onNote(hit, true);
      setTimeout(() => { toDevice(Uint8Array.of(0x80, hit, 0)); onNote(hit, false); }, 220);
    }
  });

  function onNote(midiNote, down) {
    if (down) {
      heldNotes.add(midiNote);
      if (running && modeSel.value === "wait" && curStep < timeline.length) {
        if (timeline[curStep].note === midiNote) {
          timeline[curStep].played = true;
          curStep++;
          pausedForKey = false;
          if (curStep >= timeline.length) {
            running = false;
            playBtn.textContent = "Play";
          }
        }
      }
    } else {
      heldNotes.delete(midiNote);
    }
  }

  function draw(now) {
    requestAnimationFrame(draw);
    if (canvas.hidden) return;
    const dt = lastTs ? Math.min(50, now - lastTs) : 0;
    lastTs = now;

    if (running) {
      if (modeSel.value === "wait") {
        const cur = timeline[curStep];
        if (cur) {
          if (songTimeMs + dt >= cur.start) {
            songTimeMs = cur.start;
            pausedForKey = true;
          } else {
            songTimeMs += dt;
          }
        }
      } else {
        const prev = songTimeMs;
        songTimeMs += dt;
        for (const item of timeline) {
          if (!item.played && item.start >= prev && item.start <= songTimeMs) {
            item.played = true;
            curStep = item.idx + 1;
            toDevice(Uint8Array.of(0x90, item.note, 104));
            heldNotes.add(item.note);
            setTimeout(() => {
              toDevice(Uint8Array.of(0x80, item.note, 0));
              heldNotes.delete(item.note);
            }, Math.max(90, item.end - item.start));
          }
        }
        if (timeline.length && songTimeMs > timeline[timeline.length - 1].end + 600) {
          buildTimeline();
          running = false;
          playBtn.textContent = "Play";
        }
      }
    }

    ctx.fillStyle = "#0a0e17";
    ctx.fillRect(0, 0, W, H);

    // Subtle octave gridlines
    ctx.strokeStyle = "rgba(148,163,184,0.12)";
    ctx.lineWidth = 1;
    for (const cNote of [60, 72]) {
      const g = keyGeom.get(cNote);
      if (g) { ctx.beginPath(); ctx.moveTo(g.x, 0); ctx.lineTo(g.x, HIT_Y); ctx.stroke(); }
    }

    // Falling note bars (window = 2600 ms above HIT_Y)
    const pxPerMs = HIT_Y / 2600;
    for (const item of timeline) {
      const yBottom = HIT_Y - (item.start - songTimeMs) * pxPerMs;
      const yTop = HIT_Y - (item.end - songTimeMs) * pxPerMs;
      if (yBottom < -10 || yTop > HIT_Y + 4) continue;
      const g = keyGeom.get(item.note);
      if (!g) continue;
      const col = STICKER_HEX[item.note % 12];
      const isCurrent = (item.idx === curStep);
      ctx.fillStyle = col;
      ctx.globalAlpha = item.played ? 0.35 : 0.95;
      const bx = g.x + 2, bw = Math.max(8, g.w - 4);
      const bh = Math.max(14, yBottom - yTop);
      ctx.beginPath();
      ctx.roundRect(bx, yBottom - bh, bw, bh, 6);
      ctx.fill();
      if (isCurrent && pausedForKey) {
        ctx.strokeStyle = "#ffffff";
        ctx.lineWidth = 2.5;
        ctx.stroke();
      }
      ctx.globalAlpha = 1;
      ctx.fillStyle = "#0b1120";
      ctx.font = "700 11px sans-serif";
      ctx.textAlign = "center";
      ctx.fillText(noteToName(item.note), bx + bw / 2, yBottom - 4);
    }

    // Hit line
    ctx.fillStyle = pausedForKey ? "#ffd000" : "#38bdf8";
    ctx.fillRect(0, HIT_Y - 2, W, 3);

    // Mini bottom keyboard with Rainbow Stickers
    const targetNote = (running && curStep < timeline.length) ? timeline[curStep].note : -1;
    for (const [n, g] of keyGeom.entries()) {
      if (g.black) continue;
      ctx.fillStyle = heldNotes.has(n) ? "#00e676" : (n === targetNote ? "#ffd000" : "#f1f5f9");
      ctx.fillRect(g.x + 1, HIT_Y + 1, g.w - 2, KB_H - 2);
      ctx.fillStyle = STICKER_HEX[n % 12];
      ctx.beginPath();
      ctx.arc(g.x + g.w / 2, HIT_Y + KB_H - 13, 6, 0, Math.PI * 2);
      ctx.fill();
      if (n === 60 || n === 72) {
        ctx.fillStyle = "#ffffff";
        ctx.fillRect(g.x + g.w / 2 - 2, HIT_Y + KB_H - 15, 4, 4);
      }
    }
    for (const [n, g] of keyGeom.entries()) {
      if (!g.black) continue;
      ctx.fillStyle = heldNotes.has(n) ? "#00c853" : (n === targetNote ? "#ffae00" : "#1e293b");
      ctx.fillRect(g.x, HIT_Y + 1, g.w, KB_H * 0.58);
      ctx.fillStyle = STICKER_HEX[n % 12];
      ctx.fillRect(g.x + g.w / 2 - 3, HIT_Y + KB_H * 0.58 - 8, 6, 5);
    }
  }
  requestAnimationFrame(draw);

  return {
    onNote,
    onHardwareSync(cc, val) {
      if (cc === 24) {
        const idx = val < BUILTIN_SONGS.length ? val : songs.findIndex((s) => s.fm1Index === val);
        hwKnown = idx >= 0;
        if (hwKnown && curSongIdx !== idx) {
          curSongIdx = idx;
          songSel.value = String(idx);
          bpmInp.value = String(songs[curSongIdx].bpm || 96);
          bpmVal.textContent = bpmInp.value;
          buildTimeline();
        }
      } else if (cc === 26) {
        const bpm = Math.max(50, Math.min(160, val * 2));
        if (parseInt(bpmInp.value, 10) !== bpm) {
          bpmInp.value = String(bpm);
          bpmVal.textContent = String(bpm);
          buildTimeline();
        }
      } else if (cc === 27) {
        // play_state: 0 = IDLE, 1/6/9 = interactive WAIT, 2/4/8 = hardware DEMO
        const active = val !== 0 && hwKnown;
        hwDemo = val === 2 || val === 4 || val === 8;
        if (active) {
          modeSel.value = "wait"; // let hardware drive timing without double-triggering notes!
          running = true;
          playBtn.textContent = "Stop";
          lastTs = performance.now();
        } else if (running) {
          running = false;
          pausedForKey = false;
          playBtn.textContent = "Play";
        }
      } else if (cc === 28 && hwKnown && timeline.length) {
        // in a demo the FM-1 counts a note as done when it starts: the one sounding is the step before
        const step = Math.min(hwDemo ? Math.max(0, val - 1) : val, timeline.length - 1);
        curStep = step;
        for (let i = 0; i < timeline.length; i++) timeline[i].played = i < step;
        if (timeline[step]) songTimeMs = timeline[step].start;
        pausedForKey = true;
      }
    },
    loadCustom(title, bpm, notes, slot = -1) {
      const idx = songs.findIndex((s) => s.custom);
      const entry = { title: title || "Custom Song", bpm: bpm || 100, notes, custom: true, fm1Index: slot < 0 ? -1 : BUILTIN_SONGS.length + slot };
      if (idx >= 0) songs[idx] = entry;
      else songs.push(entry);
      const pick = idx >= 0 ? idx : songs.length - 1;
      rebuildSongSelect(pick);
      curSongIdx = pick;
      if (slot >= 0) hwKnown = true;
      bpmInp.value = String(entry.bpm);
      bpmVal.textContent = String(entry.bpm);
      buildTimeline();
      canvas.hidden = false;
      toggleBtn.textContent = "Hide";
    },
  };
}

// What was fetched is another FM-1's, or from before the last recording
function forgetRecordings() {
  for (const b of recBuffers) { b.clear(); b.complete = null; }
  lastRecCounts = [0, 0, 0, 0];
  renderRecSlots();
}

function renderRecSlots() {
  if (!uiRefs || !uiRefs.recGrid) return;
  const grid = uiRefs.recGrid;
  grid.replaceChildren();
  for (let s = 0; s < 4; s++) {
    const complete = recBuffers[s].complete;
    const count = complete ? complete.filter((e) => e.vel > 0).length : lastRecCounts[s];
    const div = document.createElement("div");
    div.className = "lk-rec-slot";
    div.innerHTML = `
      <strong>My Song ${s + 1} <span style="color:var(--muted);font-weight:500">(${count} notes)</span></strong>
      <div class="lk-row" style="margin:0">
        <button type="button" class="lk-btn" data-act="fetch">Fetch</button>
        <button type="button" class="lk-btn" data-act="mid" ${complete && complete.length ? "" : "disabled"}>.mid</button>
        <button type="button" class="lk-btn" data-act="wav" ${complete && complete.length ? "" : "disabled"}>.wav</button>
      </div>
    `;
    div.querySelector('[data-act="fetch"]').addEventListener("click", () => {
      recBuffers[s].clear();
      recBuffers[s].complete = null;
      const ok = sendSysexToTarget(Uint8Array.of(0xf0, 0x7d, 0x4c, 0x4b, 0x04, s, 0xf7), uiRefs.recTarget.value);
      uiRefs.recStatus.textContent = ok
        ? `Requested My Song ${s + 1} from ${uiRefs.recTarget.value === "usb" ? "USB FM-1" : "Browser Emulator"}...`
        : "No USB FM-1 output found. Click Enable USB / OS MIDI first (allow SysEx).";
    });
    div.querySelector('[data-act="mid"]').addEventListener("click", () => {
      if (!recBuffers[s].complete) return;
      downloadBlob(buildMidiFileFromRec(recBuffers[s].complete, recVoices[s]), `littlekeys-song-${s + 1}.mid`, "audio/midi");
    });
    div.querySelector('[data-act="wav"]').addEventListener("click", () => {
      if (!recBuffers[s].complete) return;
      downloadBlob(buildWavFromRec(recBuffers[s].complete), `littlekeys-song-${s + 1}.wav`, "audio/wav");
    });
    grid.appendChild(div);
  }
}

function renderStars() {
  if (!uiRefs || !uiRefs.starsBox) return;
  const box = uiRefs.starsBox;
  box.replaceChildren();
  const total = lastStars.songs.reduce((a, b) => a + b, 0);
  const summary = document.createElement("div");
  summary.className = "lk-note";
  summary.style.marginBottom = ".35rem";
  summary.innerHTML = `<strong>Total Stars:</strong> ★ ${total} &nbsp;|&nbsp; <strong>Simon Says Best:</strong> Round ${lastStars.simonBest} &nbsp;|&nbsp; <strong>Best Streak:</strong> ${lastStars.bestStreak} notes`;
  box.appendChild(summary);
  const row = document.createElement("div");
  row.className = "lk-stars-row";
  BUILTIN_SONGS.forEach((s, i) => {
    const st = lastStars.songs[i] || 0;
    if (!st) return;
    const pill = document.createElement("span");
    pill.className = "lk-star-pill";
    pill.textContent = `${s.title}: ${"★".repeat(st)}${"☆".repeat(3 - st)}`;
    row.appendChild(pill);
  });
  if (!row.childElementCount) {
    const empty = document.createElement("span");
    empty.className = "lk-note";
    empty.textContent = "Complete any full song in Learn, Echo, or Finish-the-Line mode to earn 1–3 stars!";
    row.appendChild(empty);
  }
  box.appendChild(row);
}

function renderDevices() {
  if (!uiRefs) return;
  const wrap = uiRefs.chips;
  wrap.replaceChildren();
  let count = 0;

  for (const d of bleDevices.values()) {
    count++;
    const chip = document.createElement("span");
    chip.className = "lk-chip" + (d.isFm1 ? " fm1" : "");
    const dot = document.createElement("span");
    dot.className = "lk-dot";
    const name = document.createElement("span");
    name.textContent = `BLE: ${d.name}`;
    const tag = document.createElement("span");
    tag.className = "lk-tag";
    tag.title = "Click to switch role between FM-1 (knobs+buttons sync) and External MIDI Keyboard";
    tag.textContent = d.isFm1 ? "FM-1" : "MIDI";
    tag.addEventListener("click", () => { d.isFm1 = !d.isFm1; renderDevices(); });
    const x = document.createElement("button");
    x.type = "button";
    x.textContent = "×";
    x.title = "Disconnect";
    x.addEventListener("click", () => {
      try { if (d.device.gatt && d.device.gatt.connected) d.device.gatt.disconnect(); } catch {}
      bleDevices.delete(d.id);
      renderDevices();
    });
    chip.append(dot, name, tag, x);
    wrap.append(chip);
  }

  for (const u of usbInputs.values()) {
    if (u.port.state === "disconnected") continue;
    count++;
    const chip = document.createElement("span");
    chip.className = "lk-chip" + (u.isFm1 ? " fm1" : "");
    const chk = document.createElement("input");
    chk.type = "checkbox";
    chk.checked = u.enabled;
    chk.title = "Listen to this MIDI device";
    chk.addEventListener("change", () => {
      u.enabled = chk.checked;
      u.port.onmidimessage = u.enabled
        ? (e) => handleIncomingMidi(u.id, u.name, u.isFm1, e.data)
        : null;
    });
    const name = document.createElement("span");
    name.textContent = `USB: ${u.name}`;
    const tag = document.createElement("span");
    tag.className = "lk-tag";
    tag.title = "Click to toggle FM-1 vs External MIDI Keyboard (e.g. Xkey)";
    tag.textContent = u.isFm1 ? "FM-1" : "MIDI";
    tag.addEventListener("click", () => {
      u.isFm1 = !u.isFm1;
      for (const out of usbOutputs.values()) if (out.name === u.name) out.isFm1 = u.isFm1;
      renderDevices();
    });
    chip.append(chk, name, tag);
    wrap.append(chip);
  }

  if (count === 0) {
    const empty = document.createElement("span");
    empty.className = "lk-note";
    empty.textContent = "No Bluetooth or USB MIDI devices connected yet. Click Connect Bluetooth MIDI or Enable USB MIDI to link an FM-1, CME Xkey, or any MIDI keyboard.";
    wrap.append(empty);
  }
}

async function connectBluetoothMidi(statusFn) {
  if (!navigator.bluetooth) {
    statusFn("Web Bluetooth is not available in this browser. Use Chrome or Edge on macOS/Windows/Android, or Bluefy on iOS.");
    return;
  }
  try {
    const device = await navigator.bluetooth.requestDevice({
      filters: [{ services: [BLE_MIDI_SERVICE] }],
      optionalServices: [BLE_MIDI_SERVICE],
    });
    const server = await device.gatt.connect();
    const service = await server.getPrimaryService(BLE_MIDI_SERVICE);
    const char = await service.getCharacteristic(BLE_MIDI_CHAR);
    const name = device.name || "Bluetooth MIDI";
    const id = "ble:" + device.id;
    const entry = { id, name, device, char, isFm1: FM1_NAME_RE.test(name), queue: [], sending: false };
    const decoder = createBleDecoder((msg) => handleIncomingMidi(entry.id, entry.name, entry.isFm1, msg));
    char.addEventListener("characteristicvaluechanged", (e) => {
      if (e.target && e.target.value) decoder(e.target.value);
    });
    await char.startNotifications();
    device.addEventListener("gattserverdisconnected", () => {
      bleDevices.delete(id);
      renderDevices();
      setActivity(`${name} disconnected`);
    });
    bleDevices.set(id, entry);
    renderDevices();
    setActivity(`Connected ${name} (${entry.isFm1 ? "FM-1 full sync" : "External MIDI"})`);
    statusFn("");
  } catch (err) {
    if (err && err.name === "NotFoundError") return;
    statusFn("Bluetooth MIDI: " + (err && err.message ? err.message : String(err)));
  }
}

function refreshUsbMidi() {
  if (!webMidiAccess) return;
  const activeIn = new Set();
  for (const port of webMidiAccess.inputs.values()) {
    if (port.state === "disconnected") continue;
    const id = "usb-in:" + port.id;
    activeIn.add(id);
    if (!usbInputs.has(id)) {
      const name = port.name || "USB MIDI";
      const entry = { id, name, port, isFm1: FM1_NAME_RE.test(name), enabled: true };
      port.onmidimessage = (e) => handleIncomingMidi(entry.id, entry.name, entry.isFm1, e.data);
      usbInputs.set(id, entry);
    }
  }
  for (const id of [...usbInputs.keys()]) {
    if (!activeIn.has(id)) usbInputs.delete(id);
  }
  usbOutputs.clear();
  for (const port of webMidiAccess.outputs.values()) {
    if (port.state === "disconnected") continue;
    const name = port.name || "USB MIDI";
    const twin = [...usbInputs.values()].find((u) => u.name === name);   // its role may have been switched by hand
    usbOutputs.set("usb-out:" + port.id, { id: "usb-out:" + port.id, name, port, isFm1: twin ? twin.isFm1 : FM1_NAME_RE.test(name) });
  }
  renderDevices();
}

async function enableMultiUsbMidi(statusFn) {
  if (!navigator.requestMIDIAccess) {
    statusFn("This browser does not support Web MIDI (use Chrome, Edge, Firefox, or Opera).");
    return;
  }
  try {
    try { webMidiAccess = await navigator.requestMIDIAccess({ sysex: true }); }
    catch { webMidiAccess = await navigator.requestMIDIAccess({ sysex: false }); }
    webMidiAccess.onstatechange = refreshUsbMidi;
    refreshUsbMidi();
    if (uiRefs) uiRefs.usbBtn.textContent = "Rescan USB / OS MIDI";
    statusFn("");
  } catch (err) {
    statusFn("USB MIDI: " + (err && err.message ? err.message : String(err)));
  }
}

function buildPanelUI(statusFn) {
  injectStyles();

  const header = document.querySelector("body > header");
  if (header && !header.querySelector(".lk-nav")) {
    const nav = document.createElement("nav");
    nav.className = "lk-nav";
    nav.innerHTML = `<a href="../">Home &amp; Kid Guides</a><a href="../install/">Install on FM-1</a><a href="../manual/">Full Manual</a>`;
    header.appendChild(nav);
  }

  const main = document.querySelector("main");
  const speak = document.getElementById("speak");
  const devicebox = document.querySelector(".devicebox");
  if (!main) return;

  // 1. Falling Notes Visualizer right above the FM-1 device
  if (devicebox && !document.getElementById("lk-fall-card")) {
    fallingApi = buildFallingNotesUI(devicebox);
  }

  // 2. High-contrast Key Legend
  if (devicebox && !document.getElementById("lk-legend")) {
    const legend = document.createElement("div");
    legend.id = "lk-legend";
    legend.className = "lk-legend";
    legend.innerHTML = `
      <span class="lk-swatch"><span class="lk-sw" style="background:#ffd000"></span>Play Now (Full Bright)</span>
      <span class="lk-swatch"><span class="lk-sw" style="background:#38bdf8"></span>Next Key (Half Bright)</span>
      <span class="lk-swatch"><span class="lk-sw" style="background:#00e676"></span>Pressed Key</span>
    `;
    devicebox.insertAdjacentElement("afterend", legend);
  }

  // 3. Bluetooth MIDI & Multi-Device Hub
  const hub = document.createElement("section");
  hub.className = "lk-panel";
  hub.innerHTML = `
    <h2>Bluetooth MIDI &amp; Multi-Device Hub <span class="lk-act" id="lk-act"></span></h2>
    <div class="lk-row">
      <button type="button" class="lk-btn primary" id="lk-ble-btn">Connect Bluetooth MIDI</button>
      <button type="button" class="lk-btn" id="lk-usb-btn">Enable USB / OS MIDI (Xkey, FM-1, Keyboards)</button>
    </div>
    <div class="lk-chips" id="lk-chips"></div>
    <div class="lk-opts">
      <label><input type="checkbox" id="lk-sync" checked> Sync keys, knobs &amp; buttons to connected FM-1</label>
      <label><input type="checkbox" id="lk-pass" checked> Pass Xkey / external MIDI keyboards through to FM-1 (supports Duet Voice!)</label>
      <label><input type="checkbox" id="lk-legacy"> Legacy FM1-DAW button map (Ch 2)</label>
    </div>
    <p class="lk-note">Connect an M-VAVE FM-1 over Bluetooth or USB MIDI <em>and</em> another MIDI keyboard like a CME Xkey 37/Air at the same time. Turn on <strong>Duet Mode</strong> on the FM-1's <code>GLO</code> page (K2) so the Xkey plays a warm Rhodes or Harp companion voice alongside your child's piano!</p>
  `;

  // 4. Custom Song Composer & .mid Uploader (16 persistent flash slots!)
  const composer = document.createElement("details");
  composer.id = "lk-comp-card";
  composer.className = "lk-guide";
  composer.innerHTML = `
    <summary>Custom Song Composer &amp; .mid Uploader (16 Persistent Flash Slots)</summary>
    <div class="lk-row">
      <input type="text" class="lk-input" id="lk-c-title" maxlength="16" value="Star Wars" placeholder="Song Title (max 16)">
      <select class="lk-select" id="lk-c-slot">${Array.from({ length: 16 }, (_, i) => `<option value="${i}">Slot ${i + 1}</option>`).join("")}</select>
      <select class="lk-select" id="lk-c-icon">${ICON_NAMES.map((n, i) => `<option value="${i}" ${i === 5 ? "selected" : ""}>Icon: ${n}</option>`).join("")}</select>
      <label style="font-size:.88rem">BPM <input type="number" class="lk-input" id="lk-c-bpm" min="50" max="160" value="108" style="width:64px"></label>
      <select class="lk-select" id="lk-c-tpl">
        <option value="">Load Template...</option>
        ${Object.keys(COMPOSER_TEMPLATES).map((k) => `<option value="${k}">${k}</option>`).join("")}
      </select>
      <label class="lk-btn" style="display:inline-flex;align-items:center">Import .mid<input type="file" id="lk-c-file" accept=".mid,.midi" hidden></label>
    </div>
    <textarea class="lk-textarea" id="lk-c-notes">${COMPOSER_TEMPLATES["Star Wars"].text}</textarea>
    <p class="lk-note">Format: space-separated notes like <code>E4 D4 C4:4</code> (duration in eighth notes: <code>:1</code>=eighth, <code>:2</code>=quarter, <code>:4</code>=half, <code>:6</code>=dotted half). Notes auto-fit inside FM-1's F3–G5 range (up to 96 notes).</p>
    <div class="lk-row">
      <button type="button" class="lk-btn" id="lk-c-prev">Preview in Falling Notes</button>
      <button type="button" class="lk-btn primary" id="lk-c-emu">Upload to Browser FM-1</button>
      <button type="button" class="lk-btn teal" id="lk-c-usb">Upload to Real FM-1 (USB)</button>
      <button type="button" class="lk-btn" id="lk-c-del">Clear Slot</button>
    </div>
    <p class="lk-note" id="lk-c-status" style="color:var(--teal);font-weight:600"></p>
  `;

  // 5. Recordings Backup/Export (.mid & .wav) + Star Progress Dashboard
  const recCard = document.createElement("details");
  recCard.id = "lk-rec-card";
  recCard.className = "lk-guide";
  recCard.innerHTML = `
    <summary>Recordings Export (.mid &amp; .wav) &amp; Star Progress Dashboard</summary>
    <div class="lk-row">
      <label style="font-size:.88rem">Source:
        <select class="lk-select" id="lk-r-target">
          <option value="emu">Browser Emulator</option>
          <option value="usb">Real FM-1 (USB MIDI)</option>
        </select>
      </label>
      <button type="button" class="lk-btn primary" id="lk-r-refresh">Refresh Stars &amp; Recordings</button>
    </div>
    <p class="lk-note" id="lk-r-status" style="color:var(--teal);font-weight:600">Switch on the emulator (or connect your FM-1 via USB MIDI) and click Refresh.</p>
    <div id="lk-stars-box"></div>
    <div class="lk-rec-grid" id="lk-r-grid"></div>
  `;

  // 6. Quick Controls & Kid Learning Guide (v2.0)
  const guide = document.createElement("details");
  guide.className = "lk-guide";
  guide.open = true;
  guide.innerHTML = `
    <summary>Quick Controls &amp; Kid Learning Guide (v2.0)</summary>
    <div class="lk-grid">
      <div>
        <h3>6 Modes (Press SEL)</h3>
        <ul>
          <li><strong>LEARN</strong>: Follow bright key (+ next key hint) &amp; earn 1–3 ★</li>
          <li><strong>DEMO</strong>: Watch keys light up (current bright, next half-bright)</li>
          <li><strong>ECHO</strong>: Listen once, then repeat the pattern</li>
          <li><strong>FINISH</strong>: Call-and-response — FM-1 plays the line, child pokes the final note!</li>
          <li><strong>SIMON</strong>: Ear-training memory game that grows +1 note per round</li>
          <li><strong>FREE</strong>: Open piano play with 19 dry/sculpted voices</li>
        </ul>
      </div>
      <div>
        <h3>Sound, Stickers &amp; Practice</h3>
        <ul>
          <li><strong>FX</strong>: 19 voices (Concert Grand, Felt, Toy Piano + 16 GM), Sustain (K3), <strong>Backing Chords</strong> (K4), <strong>Rainbow Stickers</strong> (EDIT), Alert Sound (K1)</li>
          <li><strong>ENV</strong>: Toggle <strong>Memorize</strong> (wrong press reveals the right key!)</li>
          <li><strong>LFO</strong>: Toggle <strong>Woodblock Metronome</strong> (4-dot visual beat)</li>
          <li><strong>ARP</strong>: Sections, <code>SHORT/MED/LONG/GROW/FULL</code>, Timing alerts, Repeat, Total Stars</li>
          <li><strong>GLO</strong>: Bluetooth MIDI, <strong>Duet Companion Voice</strong> (K2), <strong>Sleep Timer</strong> (K3), <strong>Idle Wave</strong> (K4)</li>
        </ul>
      </div>
      <div>
        <h3>Suggested 3-Year-Old Workflow</h3>
        <ul>
          <li><strong>Day 1 (Finish the Line):</strong> Pick <em>Hot Cross Buns</em> (bun icon), set <strong>SEL</strong> to <code>FINISH</code>, press <strong>PLAY</strong> — child pokes the big red C4 sticker!</li>
          <li><strong>Week 1 (Lights &amp; Chords):</strong> Switch to <code>LEARN</code> with Rainbow Stickers + Gentle Backing Chords ON.</li>
          <li><strong>Week 2 (Echo &amp; Grow):</strong> Press <strong>ARP</strong> → <code>K2</code> to <code>GROW</code>, set <strong>SEL</strong> to <code>ECHO</code>, press <strong>PLAY</strong>!</li>
          <li><strong>Playtime (Simon &amp; Duet):</strong> Try <code>SIMON</code> for ear training, or link an Xkey in Duet Mode (<code>GLO → K2</code>) to jam together!</li>
        </ul>
      </div>
    </div>
  `;

  if (speak) {
    main.insertBefore(hub, speak);
    main.insertBefore(composer, speak);
    main.insertBefore(recCard, speak);
    main.insertBefore(guide, speak);
  } else {
    main.append(hub, composer, recCard, guide);
  }

  uiRefs = {
    chips: hub.querySelector("#lk-chips"),
    activity: hub.querySelector("#lk-act"),
    bleBtn: hub.querySelector("#lk-ble-btn"),
    usbBtn: hub.querySelector("#lk-usb-btn"),
    compStatus: composer.querySelector("#lk-c-status"),
    recStatus: recCard.querySelector("#lk-r-status"),
    recTarget: recCard.querySelector("#lk-r-target"),
    recGrid: recCard.querySelector("#lk-r-grid"),
    starsBox: recCard.querySelector("#lk-stars-box"),
  };

  uiRefs.bleBtn.addEventListener("click", () => connectBluetoothMidi(statusFn));
  uiRefs.usbBtn.addEventListener("click", () => enableMultiUsbMidi(statusFn));
  hub.querySelector("#lk-sync").addEventListener("change", (e) => { syncToFm1 = e.target.checked; });
  hub.querySelector("#lk-pass").addEventListener("change", (e) => { passExtToFm1 = e.target.checked; });
  hub.querySelector("#lk-legacy").addEventListener("change", (e) => { legacyDawCompat = e.target.checked; });

  // Composer handlers
  const cTitle = composer.querySelector("#lk-c-title");
  const cSlot = composer.querySelector("#lk-c-slot");
  const cIcon = composer.querySelector("#lk-c-icon");
  const cBpm = composer.querySelector("#lk-c-bpm");
  const cNotes = composer.querySelector("#lk-c-notes");
  const cTpl = composer.querySelector("#lk-c-tpl");
  const cFile = composer.querySelector("#lk-c-file");

  cTpl.addEventListener("change", () => {
    const t = COMPOSER_TEMPLATES[cTpl.value];
    if (!t) return;
    cTitle.value = t.title;
    cBpm.value = String(t.bpm);
    cIcon.value = String(t.icon);
    cNotes.value = t.text;
    uiRefs.compStatus.textContent = `Loaded template "${t.title}".`;
  });

  cFile.addEventListener("change", async () => {
    const f = cFile.files && cFile.files[0];
    if (!f) return;
    try {
      const parsed = parseMidiFile(await f.arrayBuffer());
      cTitle.value = f.name.replace(/\.(mid|midi)$/i, "").slice(0, 16);
      cBpm.value = String(parsed.bpm);
      cNotes.value = parsed.notes.map((n) => `${noteToName(n.note)}${n.dur !== 2 ? ":" + n.dur : ""}`).join(" ");
      uiRefs.compStatus.textContent = `Imported ${parsed.notes.length} melody notes (${parsed.bpm} BPM) from ${f.name}!`;
    } catch (err) {
      uiRefs.compStatus.textContent = "MIDI import error: " + (err.message || err);
    }
    cFile.value = "";
  });

  function buildUploadSysex() {
    const notes = parseNoteText(cNotes.value);
    if (!notes.length) {
      uiRefs.compStatus.textContent = "Enter at least one valid note (like C4 D4 E4).";
      return null;
    }
    const slot = parseInt(cSlot.value, 10) || 0;
    const bpm = Math.max(50, Math.min(160, parseInt(cBpm.value, 10) || 100));
    const icon = parseInt(cIcon.value, 10);
    const titleStr = (cTitle.value || `Custom ${slot + 1}`).slice(0, 16).padEnd(16, " ");
    const out = [0xf0, 0x7d, 0x4c, 0x4b, 0x02, slot & 0x0f, Math.round(bpm / 2) & 0x7f, icon & 0x7f];
    for (let i = 0; i < 16; i++) {
      const cc = titleStr.charCodeAt(i);
      out.push(cc >= 32 && cc < 127 ? cc : 32);
    }
    out.push(notes.length & 0x7f);
    for (const n of notes) out.push(n.note & 0x7f, n.dur & 0x0f);
    out.push(0xf7);
    return { bytes: Uint8Array.from(out), notes, bpm, slot, title: cTitle.value || `Custom ${slot + 1}` };
  }

  composer.querySelector("#lk-c-prev").addEventListener("click", () => {
    const built = buildUploadSysex();
    if (!built || !fallingApi) return;
    fallingApi.loadCustom(built.title, built.bpm, built.notes);
    uiRefs.compStatus.textContent = `Loaded "${built.title}" (${built.notes.length} notes) into Falling Notes!`;
  });
  composer.querySelector("#lk-c-emu").addEventListener("click", () => {
    const built = buildUploadSysex();
    if (!built) return;
    sendSysexToTarget(built.bytes, "emu");
    if (fallingApi) fallingApi.loadCustom(built.title, built.bpm, built.notes, built.slot);
  });
  composer.querySelector("#lk-c-usb").addEventListener("click", () => {
    const built = buildUploadSysex();
    if (!built) return;
    const ok = sendSysexToTarget(built.bytes, "usb");
    if (!ok) uiRefs.compStatus.textContent = "No USB FM-1 found. Click Enable USB / OS MIDI above first (allow SysEx).";
    else if (fallingApi) fallingApi.loadCustom(built.title, built.bpm, built.notes, built.slot);
  });
  composer.querySelector("#lk-c-del").addEventListener("click", () => {
    const slot = parseInt(cSlot.value, 10) || 0;
    sendSysexToTarget(Uint8Array.of(0xf0, 0x7d, 0x4c, 0x4b, 0x03, slot & 0x0f, 0xf7), "emu");
    sendSysexToTarget(Uint8Array.of(0xf0, 0x7d, 0x4c, 0x4b, 0x03, slot & 0x0f, 0xf7), "usb");
  });

  // Recordings & Stars refresh
  uiRefs.recTarget.addEventListener("change", forgetRecordings);
  recCard.querySelector("#lk-r-refresh").addEventListener("click", () => {
    const t = uiRefs.recTarget.value;
    forgetRecordings();
    const ok = sendSysexToTarget(Uint8Array.of(0xf0, 0x7d, 0x4c, 0x4b, 0x01, 0xf7), t);
    sendSysexToTarget(Uint8Array.of(0xf0, 0x7d, 0x4c, 0x4b, 0x05, 0xf7), t);
    if (!ok) uiRefs.recStatus.textContent = "No USB FM-1 found. Connect FM-1 via USB and click Enable USB / OS MIDI (allow SysEx).";
  });

  renderDevices();
  renderRecSlots();
  renderStars();
}

export function attach(ctx) {
  emuNode = ctx.node;
  const statusFn = ctx.status || (() => {});
  buildPanelUI(statusFn);

  // Forward outgoing emulator MIDI & capture SysEx replies from emulator!
  fromDevice((msg) => {
    if (!msg || !msg.length) return;
    if (msg[0] === 0xf0) {
      handleLkSysex(msg);
      return;
    }
    if (fallingApi) {
      const hi = msg[0] & 0xf0;
      const ch = msg[0] & 0x0f;
      if (ch === CTL_CH && hi === 0xb0 && msg[1] >= 24 && msg[1] <= 28) {
        fallingApi.onHardwareSync(msg[1], msg[2] || 0);
        return; // status broadcast only, never echo back to hardware
      }
      if (ch !== CTL_CH) {
        if (hi === 0x90 && (msg[2] || 0) > 0) fallingApi.onNote(msg[1], true);
        else if (hi === 0x80 || (hi === 0x90 && (msg[2] || 0) === 0)) fallingApi.onNote(msg[1], false);
      }
    }
    if (!syncToFm1) return;
    const noteOff = (msg[0] & 0xf0) === 0x80;   // always sent: a key let go here must not keep sounding there
    if (!noteOff && performance.now() < suppressOutUntil) return;
    sendToAllFm1(msg);
  });
}
