# Little Keys Manual

Complete reference for **Little Keys** on the M-VAVE FM-1 and the [online web app](../emu/).

![Learn Mode](img/learn.png)
![Practice & Patterns](img/practice.png)
![Sound & Sustain](img/sustain.png)
![Echo Your Turn](img/echo.png)

---

## Hardware Controls Reference

### Main Screen (`HOME`)

| Control | Function |
|---|---|
| **`PLAY`** | Start / stop Learn, Demo, Echo, or Recording playback |
| **`REC`** | Arm recording (starts on first note) / stop and save to flash |
| **`SELECT` / `K1`** | Scroll songs (`1–22` built-in + `My Song 1–4` recordings) |
| **`PRESETS` / `K2`** | Switch voice (16 dry piano, keyboard, and mallet voices) |
| **`K3`** | Default Sustain hold after key release (`OFF`, `100ms` – `3.0s`) |
| **`K4`** | Tempo / Metronome BPM (`50 – 160 BPM`) |
| **`SEL`** | Cycle Mode: **`LEARN`** → **`DEMO`** → **`ECHO`** → **`FREE`** |
| **`ALGORITHM`** | Prev / Next **Section** when pattern size ≠ `FULL`; otherwise cycles Mode |
| **`ENV`** | Toggle **Memorize Mode** (hides keys; wrong key reveals right key!) |
| **`LFO`** | Toggle **Woodblock Metronome** (accented 4/4 click + beat LED) |
| **`ARP`** | Open / close **Practice & Patterns** page |
| **`FX`** | Open / close **Sound & Sustain** page |
| **`SEQ`** | Open / close **My Recordings** page |
| **`GLO`** | Open / close **Bluetooth MIDI** page |
| **`EDIT`** | Toggle **`KID LOUD`** (fixed loud velocity) vs. **`DYNAMIC`** touch velocity |
| **`OCT-` / `OCT+`** | Shift keyboard octave (`-2 .. +2`; default `0` = `F3..G5`) |
| **`SAVE`** | Save all settings to flash (survives power-off) |

### Practice & Patterns Page (`ARP`)

| Control | Function |
|---|---|
| **`K1` / `SELECT` / `OCT-` / `OCT+`** | Move to Previous / Next musical section (`S1/N .. SN/N`) |
| **`K2` / `PRESETS`** | Pattern Size: **`FULL`**, **`SHORT`** (3–5 notes), **`MED`** (1 phrase), **`LONG`** (2 phrases), **`GROW`** (auto short → long on clean passes) |
| **`K3`** | On-Time Rhythm Alert: **`OFF`**, **`EASY`** (±42%), **`STRICT`** (±24%) |
| **`K4`** | Tempo (`50–160 BPM`) |
| **`SEL`** | Toggle **Repeat Pattern** (`ON` loops section / repeats Echo; `OFF` stops once) |
| **`ENV` / `LFO` / `PLAY`** | Toggle Memorize, toggle Metronome, or Start/Stop right from this page |

### Sound & Sustain Page (`FX`)

| Control | Function |
|---|---|
| **`K1`** | Toggle **Alert Sounds** (`ON`/`OFF` for wrong-key conga & off-beat claves cues) |
| **`K2` / `PRESETS`** | Switch piano/mallet voice |
| **`K3`** | Adjust Default Sustain (`OFF` .. `3.0s`) |
| **`SEL`** | Toggle **Next-Key Dim Hint** (`ON`/`OFF`) |

### Recordings (`SEQ`) & Bluetooth MIDI (`GLO`)

* **`SEQ`:** `K1` selects slot `1–4`; `REC` records into that slot; `PLAY` plays it back with lit keys; `SEL` clears the slot. Recordings are saved automatically to flash and also appear at the end of the main song list so you can practice them in `LEARN` or `ECHO` mode!
* **`GLO`:** Shows Peripheral advertising status (`FM-1 XXXX`) and scans for nearby Bluetooth MIDI keyboards (Central mode). Turn `K1` to pick a device, press `SAVE` to connect, or press `SEL` to turn Bluetooth radio on/off.

---

## LED Guide

* **Bright White Key LED:** Current target key to press (or currently pressed / sounding key).
* **Mid White Key LED:** Next upcoming key (when Next Hint is ON and Memorize is OFF).
* **Dim Key LEDs:** Middle C (`C4`) and High C (`C5`) landmarks.
* **`PLAY` Green LED:** Active playback / learning.
* **`PLAY` Red Flash:** Wrong key pressed or off-beat timing alert (`TOO FAST!` / `TOO SLOW!`).
* **`ENV` Lit:** Memorize Mode is ON.
* **`LFO` Pulsing:** Metronome is ON (bright on beat 1, mid on beats 2–4).
* **`ARP` Lit / Mid:** Practice page open / Section pattern active.

---

## 22 Built-In Songs (All Fit on `F3–G5` at Octave 0)

* **EASY (3–4 notes):** Hot Cross Buns, Rain Rain Go Away, Mary Had a Lamb, Baby Shark, Three Blind Mice
* **RHYME (5–6 notes):** Twinkle Twinkle, ABC Song, Baa Baa Blk Sheep, Jingle Bells, London Bridge, Row Row Your Boat, Ode to Joy
* **FUN (1 octave):** Old MacDonald, Wheels on the Bus, Itsy Bitsy Spider, Are You Sleeping, If You're Happy, Happy Birthday, Head & Shoulders, Ring Around Rosie
* **BLK KEY (black keys only):** Mary (Black Keys), Old Mac (Black)

---

## MIDI & Bluetooth MIDI Protocol (USB + BLE + Online App)

Little Keys separates musical performance from panel controls so external keyboards (like a **CME Xkey 37 / Air** or a stock FM-1) never accidentally move knobs or buttons:

* **Channels 1–15 (Musical Input & Output):**
  * Keys send/receive **Note On / Off** (Ch 1 out; any Ch 1–15 in).
  * **CC 64:** Sustain pedal (combines cleanly with Default Sustain).
  * **Program Change (`0xC0`):** Selects matching dry voice.
  * **CC 120 / 123:** All Sound / All Notes Off.
* **Channel 16 (FM-1 Panel Sync — Buttons, Encoders & Master):**
  * **Note On/Off `0..13`:** Panel buttons (`0 FX`, `1 SEL`, `2 ENV`, `3 LFO`, `4 EDIT`, `5 GLO`, `6 HOME`, `7 SAVE`, `8 ARP`, `9 SEQ`, `10 PLAY`, `11 REC`, `12 OCT-`, `13 OCT+`).
  * **CC `16..22`:** Relative encoders (`64 + delta`: `16 SELECT`, `17 ALGO`, `18 PRESET`, `19 K1`, `20 K2`, `21 K3`, `22 K4`).
  * **CC `7`:** Master volume knob (`0..127`).

In the [online app](../emu/), connect an FM-1 over Web Bluetooth MIDI (or USB MIDI) and optionally plug in a second MIDI device like a **CME Xkey** at the same time — keys, knobs, and buttons stay synced, and external keyboards pass through to the FM-1 without echo loops or BLE aftertouch flooding.

---

## Compatibility & Updating

* **Flash chips:** Supports both **Puya `P25Q80` (`0x856014`)** and **UC25HQ80 (`0xB36014`)** in both the firmware and the Felucca update loader.
* **Other firmwares:** Little Keys uses its own flash store layout (`LKY2` settings, `LKR1` recordings) and does not read projects or samples from other FM-1 firmwares. Upgrading from earlier Little Keys versions (`LKY1`) migrates your settings and keeps all 4 recordings intact.
