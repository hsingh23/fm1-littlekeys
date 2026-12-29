// SPDX-License-Identifier: MPL-2.0
// Little Keys online app extension (app/web/emu/app.js -> bundled as app_own.js by fm1-base):
// - Direct Web Bluetooth MIDI (GATT 03b80e5a-ede8-4b33-a751-6ce34ec4c700) for M-VAVE FM-1 & BLE keyboards
// - Multi-device Web MIDI (USB + OS BLE, e.g. CME Xkey 37 / Xkey Air + FM-1 simultaneously)
// - Full two-way FM-1 panel sync (all 27 keys, 14 buttons, 7 encoders, MASTER knob via MIDI Ch 16)
// - Xkey / external keyboard pass-through to connected FM-1 (drops poly-aftertouch on BLE, zero echo loops)

import { toDevice, fromDevice } from "./parts/midi.js";

const BLE_MIDI_SERVICE = "03b80e5a-ede8-4b33-a751-6ce34ec4c700";
const BLE_MIDI_CHAR = "7772e5db-3868-4112-a1a9-f2669d106bf3";
const FM1_NAME_RE = /fm-?1|m-?vave|little\s*keys|sinco|6snowflake|felucca/i;
const CTL_CH = 15; // MIDI Ch 16 (0-indexed): FM-1 panel buttons (Note 0..13) & encoders (CC 16..22, CC 7 Master)

const BTN_NAMES = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT-", "OCT+"];
const ENC_NAMES = ["SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"];
const NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"];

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
    // byte 0 is BLE MIDI header (0x80..0xBF)
    let i = 1;
    while (i < len) {
      const b = dataView.getUint8(i++);
      if (inSysex) {
        if (b & 0x80) {
          // Timestamp before F7 or realtime inside SysEx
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
          // fall through to treat b as timestamp
        } else {
          sysex.push(b);
          continue;
        }
      }

      if (b & 0x80) {
        // Timestamp byte precedes every message in BLE MIDI
        if (i >= len) break;
        const next = dataView.getUint8(i);
        if (next & 0x80) {
          i++;
          if (next === 0xf0) {
            inSysex = true;
            sysex = [0xf0];
            running = 0;
            cur = [];
            continue;
          }
          if (next >= 0xf8) {
            onMsg(Uint8Array.of(next));
            continue;
          }
          if (next === 0xf7) continue;
          running = next < 0xf0 ? next : 0;
          cur = [next];
          if (msgLen(next) === 1) {
            onMsg(Uint8Array.from(cur));
            cur = [];
          }
        } else if (running) {
          // Running status message after timestamp byte
          i++;
          cur = [running, next];
          if (cur.length >= msgLen(running)) {
            onMsg(Uint8Array.from(cur));
            cur = [];
          }
        }
      } else {
        // Data byte continuing current message or running status
        if (!cur.length && running) cur = [running];
        if (!cur.length) continue;
        cur.push(b);
        if (cur.length >= msgLen(cur[0])) {
          onMsg(Uint8Array.from(cur));
          cur = [];
        }
      }
    }
  };
}

function encodeBleMidi(msg) {
  const t = Math.floor(performance.now()) & 0x1fff;
  const header = 0x80 | ((t >> 7) & 0x3f);
  const ts = 0x80 | (t & 0x7f);
  const out = new Uint8Array(2 + msg.length);
  out[0] = header;
  out[1] = ts;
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
  if (hi === 0x90 && d2 > 0) {
    return `Note ${NOTE_NAMES[d1 % 12]}${Math.floor(d1 / 12) - 1} (ch${ch})`;
  }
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
.lk-panel { margin: 1.2rem 0 0; padding: 1rem 1.2rem; background: var(--card); border: 1px solid var(--rule); border-radius: 14px; }
.lk-panel h2 { font: 700 1.1rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0 0 .5rem; display: flex; align-items: center; gap: .6rem; flex-wrap: wrap; }
.lk-row { display: flex; flex-wrap: wrap; gap: .55rem .9rem; align-items: center; margin: .45rem 0; }
.lk-btn { font: 600 .92rem inherit; color: var(--ink); background: var(--ground); border: 1px solid var(--muted); border-radius: 8px; padding: .35em .85em; cursor: pointer; min-height: 2.2em; }
.lk-btn.primary { background: var(--accent); color: #fffaf1; border-color: transparent; }
.lk-btn:disabled { opacity: .5; cursor: not-allowed; }
.lk-chips { display: flex; flex-wrap: wrap; gap: .45rem; margin: .5rem 0; }
.lk-chip { display: inline-flex; align-items: center; gap: .45rem; padding: .28em .65em; border-radius: 999px; background: var(--ground); border: 1px solid var(--rule); font-size: .88rem; }
.lk-chip.fm1 { border-color: var(--teal); }
.lk-dot { width: 8px; height: 8px; border-radius: 50%; background: var(--teal); display: inline-block; }
.lk-chip button { border: 0; background: transparent; color: var(--muted); cursor: pointer; font: 700 .85rem inherit; padding: 0 .2em; }
.lk-chip button:hover { color: var(--bad); }
.lk-tag { font-size: .78rem; font-weight: 700; padding: .1em .45em; border-radius: 5px; background: var(--rule); color: var(--ink); cursor: pointer; }
.lk-chip.fm1 .lk-tag { background: var(--teal); color: #0e1d1b; }
.lk-act { font-size: .85rem; color: var(--teal); font-weight: 600; margin-left: auto; min-height: 1.2em; }
.lk-note { font-size: .88rem; color: var(--muted); margin: .35rem 0 0; }
.lk-opts { display: flex; flex-wrap: wrap; gap: .45rem 1.2rem; align-items: center; font-size: .9rem; margin: .5rem 0; }
.lk-opts label { display: inline-flex; align-items: center; gap: .4rem; cursor: pointer; }
.lk-guide { margin: 1.2rem 0 0; padding: 1rem 1.2rem; background: var(--card); border: 1px solid var(--rule); border-radius: 14px; }
.lk-guide summary { cursor: pointer; font: 700 1.05rem "Barlow Semi Condensed", "Barlow", sans-serif; }
.lk-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(15rem, 1fr)); gap: .8rem 1.4rem; margin-top: .7rem; font-size: .92rem; }
.lk-grid h3 { font: 700 .98rem "Barlow Semi Condensed", "Barlow", sans-serif; margin: 0 0 .25rem; color: var(--accent); }
.lk-grid ul { margin: 0; padding-left: 1.15rem; }
.lk-grid li { margin-bottom: .2rem; }
.lk-nav { display: flex; flex-wrap: wrap; gap: .8rem; align-items: center; font-size: .92rem; }
`;
  document.head.appendChild(st);
}

// Persistent state for connected BLE & multi-USB MIDI devices
const bleDevices = new Map(); // id -> { id, name, device, char, isFm1, queue, sending }
const usbInputs = new Map();  // id -> { id, name, port, isFm1, enabled }
const usbOutputs = new Map(); // id -> { id, name, port, isFm1 }
let webMidiAccess = null;
let emuNode = null;
let syncToFm1 = true;
let passExtToFm1 = true;
let legacyDawCompat = false;
let suppressOutUntil = 0; // avoids echo loop when an FM-1 triggers the emulator
let uiRefs = null;

function setActivity(text) {
  if (!uiRefs || !text) return;
  uiRefs.activity.textContent = text;
}

function sendToBleDevice(entry, msg) {
  if (!entry || !entry.char || !msg || !msg.length) return;
  // Drop Poly Aftertouch (0xA0..0xAF) and SysEx > 18B on BLE MIDI (prevents CME Xkey flooding BLE!)
  const hi = msg[0] & 0xf0;
  if (hi === 0xa0 || msg[0] === 0xf0 || msg[0] >= 0xf8) return;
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
        // Device disconnected or busy; stop draining on fatal error
        if (!entry.device.gatt || !entry.device.gatt.connected) {
          entry.queue.length = 0;
          break;
        }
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

function handleIncomingMidi(sourceId, sourceName, isFm1, rawMsg) {
  if (!rawMsg || !rawMsg.length) return;
  const msg = rawMsg instanceof Uint8Array ? rawMsg : Uint8Array.from(rawMsg);
  const st = msg[0];
  if (st === 0xf8 || st === 0xfe) return; // ignore clock / active sensing noise

  const hi = st & 0xf0;
  const ch = st & 0x0f;
  const d1 = msg[1] || 0;
  const d2 = msg[2] || 0;

  // Prevent echoing FM-1 panel/note events back to the FM-1
  if (isFm1) suppressOutUntil = performance.now() + 90;

  // 1. Handle FM-1 Ch 16 panel control (all 14 buttons, 7 encoders, MASTER knob)
  if (ch === CTL_CH) {
    if (hi === 0xb0 && d1 === 7 && emuNode) {
      // Master volume knob (0..127 -> 0..4096)
      const val = Math.round((d2 * 4096) / 127);
      emuNode.port.postMessage({ type: "master", value: val });
      setActivity(`${sourceName}: MASTER ${Math.round((d2 * 100) / 127)}%`);
      return;
    }
    // Buttons (0x9F/0x8F) & Encoders (0xBF CC 16..22) go straight into the firmware's poll_midi_in()!
    toDevice(msg);
    const label = formatMidiActivity(msg);
    if (label) setActivity(`${sourceName}: ${label}`);
    return;
  }

  // 2. Optional legacy FM1-DAW / fm1-sampler compatibility (Ch 2 buttons + Ch 1 CC 16..22) ONLY for FM-1
  if (isFm1 && legacyDawCompat) {
    if (ch === 1 && (hi === 0x90 || hi === 0x80) && d1 < 14) {
      // Remap fm1-sampler order (0 OCT-, 1 OCT+, 2 FX..13 REC) -> Little Keys Ch 16 B_*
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

  // 3. Musical messages (Ch 1..15: Notes, Sustain CC64, Program Change — from Xkey, stock FM-1, BLE/USB keyboards)
  if (hi === 0x90 || hi === 0x80 || (hi === 0xb0 && (d1 === 64 || d1 === 120 || d1 === 123)) || hi === 0xc0) {
    toDevice(msg);
    const label = formatMidiActivity(msg);
    if (label) setActivity(`${sourceName}: ${label}`);

    // Xkey / External Keyboard -> Connected FM-1 pass-through (just like fm1-sampler, zero echo loop!)
    if (!isFm1 && passExtToFm1) {
      sendToAllFm1(msg, sourceId);
    }
  }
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
    tag.addEventListener("click", () => {
      d.isFm1 = !d.isFm1;
      renderDevices();
    });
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
    const entry = {
      id,
      name,
      device,
      char,
      isFm1: FM1_NAME_RE.test(name),
      queue: [],
      sending: false,
    };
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
    if (err && err.name === "NotFoundError") return; // user cancelled picker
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
    usbOutputs.set("usb-out:" + port.id, { id: "usb-out:" + port.id, name, port, isFm1: FM1_NAME_RE.test(name) });
  }
  renderDevices();
}

async function enableMultiUsbMidi(statusFn) {
  if (!navigator.requestMIDIAccess) {
    statusFn("This browser does not support Web MIDI (use Chrome, Edge, Firefox, or Opera).");
    return;
  }
  try {
    webMidiAccess = await navigator.requestMIDIAccess({ sysex: false });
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

  // Add quick nav links in header back to Home, Installer, Manual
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

  const section = document.createElement("section");
  section.className = "lk-panel";
  section.innerHTML = `
    <h2>Bluetooth MIDI &amp; Multi-Device Hub <span class="lk-act" id="lk-act"></span></h2>
    <div class="lk-row">
      <button type="button" class="lk-btn primary" id="lk-ble-btn">Connect Bluetooth MIDI</button>
      <button type="button" class="lk-btn" id="lk-usb-btn">Enable USB / OS MIDI (Xkey, FM-1, Keyboards)</button>
    </div>
    <div class="lk-chips" id="lk-chips"></div>
    <div class="lk-opts">
      <label><input type="checkbox" id="lk-sync" checked> Sync keys, knobs &amp; buttons to connected FM-1</label>
      <label><input type="checkbox" id="lk-pass" checked> Pass Xkey / external MIDI keyboards through to FM-1</label>
      <label><input type="checkbox" id="lk-legacy"> Legacy FM1-DAW button map (Ch 2)</label>
    </div>
    <p class="lk-note">Connect an M-VAVE FM-1 (Little Keys or stock V14–V16) over Bluetooth or USB MIDI <em>and</em> another MIDI keyboard like a CME Xkey 37/Air at the same time. Little Keys syncs all 14 buttons, 7 encoders, and MASTER volume on MIDI Ch 16 so external keyboards on Ch 1–15 never collide.</p>
  `;

  const guide = document.createElement("details");
  guide.className = "lk-guide";
  guide.open = true;
  guide.innerHTML = `
    <summary>Quick Controls &amp; Kid Learning Guide (Click to collapse)</summary>
    <div class="lk-grid">
      <div>
        <h3>Core Controls</h3>
        <ul>
          <li><strong>PLAY</strong>: Start/stop Learn, Demo, or Echo mode</li>
          <li><strong>K1 / SELECT</strong>: Scroll 22 songs + 4 recordings</li>
          <li><strong>K2 / PRESETS</strong>: Switch 16 dry piano &amp; mallet voices</li>
          <li><strong>K3</strong>: Default Sustain (<code>OFF</code> to <code>3.0s</code>)</li>
          <li><strong>K4</strong>: Tempo / Metronome BPM (<code>50–160</code>)</li>
          <li><strong>SEL</strong>: Mode: <code>LEARN</code> → <code>DEMO</code> → <code>ECHO</code> → <code>FREE</code></li>
        </ul>
      </div>
      <div>
        <h3>Practice, Alerts &amp; Memory</h3>
        <ul>
          <li><strong>ENV</strong>: Toggle <strong>Memorize</strong> (hides keys; wrong press reveals the right key!)</li>
          <li><strong>LFO</strong>: Toggle <strong>Woodblock Metronome</strong> (LED pulses on the beat)</li>
          <li><strong>ARP</strong>: Open <strong>Practice &amp; Patterns</strong> (<code>K1/OCT</code> section, <code>K2</code> size: <code>SHORT</code>/<code>MED</code>/<code>LONG</code>/<code>GROW</code>/<code>FULL</code>, <code>K3</code> timing: <code>OFF</code>/<code>EASY</code>/<code>STRICT</code>, <code>SEL</code> repeat)</li>
          <li><strong>REC</strong>: Record &amp; auto-save to 4 flash slots (<code>SEQ</code> manages slots)</li>
        </ul>
      </div>
      <div>
        <h3>Suggested 3-Year-Old Workflow</h3>
        <ul>
          <li><strong>Step 1 (Lights):</strong> Pick <em>Hot Cross Buns</em>, press <strong>PLAY</strong> in <code>LEARN</code> mode, poke the bright key.</li>
          <li><strong>Step 2 (Echo):</strong> Press <strong>ARP</strong> → <code>K2</code> to <strong>GROW</strong>, return Home, set <strong>SEL</strong> to <code>ECHO</code>, press <strong>PLAY</strong>: listen once, then repeat!</li>
          <li><strong>Step 3 (Memory):</strong> Tap <strong>ENV</strong> (Memorize) + <strong>LFO</strong> (Metronome) to build ear &amp; rhythm!</li>
        </ul>
      </div>
    </div>
  `;

  if (speak) {
    main.insertBefore(section, speak);
    main.insertBefore(guide, speak);
  } else {
    main.append(section, guide);
  }

  uiRefs = {
    chips: section.querySelector("#lk-chips"),
    activity: section.querySelector("#lk-act"),
    bleBtn: section.querySelector("#lk-ble-btn"),
    usbBtn: section.querySelector("#lk-usb-btn"),
  };

  uiRefs.bleBtn.addEventListener("click", () => connectBluetoothMidi(statusFn));
  uiRefs.usbBtn.addEventListener("click", () => enableMultiUsbMidi(statusFn));
  section.querySelector("#lk-sync").addEventListener("change", (e) => { syncToFm1 = e.target.checked; });
  section.querySelector("#lk-pass").addEventListener("change", (e) => { passExtToFm1 = e.target.checked; });
  section.querySelector("#lk-legacy").addEventListener("change", (e) => { legacyDawCompat = e.target.checked; });

  renderDevices();
}

export function attach(ctx) {
  emuNode = ctx.node;
  const statusFn = ctx.status || (() => {});
  buildPanelUI(statusFn);

  // Forward outgoing emulator MIDI (keys on Ch 1 + buttons/encoders/master on Ch 16) to connected FM-1(s)
  fromDevice((msg) => {
    if (!syncToFm1 || !msg || !msg.length) return;
    if (performance.now() < suppressOutUntil) return;
    sendToAllFm1(msg);
  });
}
