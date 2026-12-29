# Little Keys v2.0 Manual

Complete reference for **Little Keys v2.0** on the M-VAVE FM-1 and the [online companion app](../emu/).

![Learn Mode with Icons & Rainbow Stickers](img/learn.png)
![Finish the Line Mode](img/finish.png)
![Simon Says Game](img/simon.png)
![Practice, Patterns & Stars](img/practice.png)

---

## Hardware Controls Reference

### Main Screen (`HOME`)

| Control | Function |
|---|---|
| **`HOME`** | Return to Main screen; press **`HOME`** again on Main screen to toggle **Falling Notes Visualizer** ↔ **Classic Big-Note Card** |
| **`PLAY`** | Start / stop Learn, Demo, Echo, Finish-the-Line, Simon Says, or Recording playback |
| **`REC`** | Arm recording (starts on first note) / stop and save to flash |
| **`SELECT` / `K1`** | Scroll songs (`22` built-in + populated custom slots `1–16` + `My Song 1–4` recordings) |
| **`PRESETS` / `K2`** | Switch voice (**19** dry & sculpted piano, keyboard, and mallet voices) |
| **`K3`** | Default Sustain hold after key release (`OFF`, `100ms` – `3.0s`) |
| **`K4`** | Tempo / Metronome BPM (`50 – 160 BPM`) |
| **`SEL`** | Cycle Mode: **`LEARN`** → **`DEMO`** → **`ECHO`** → **`FINISH`** → **`SIMON`** → **`FREE`** |
| **`ALGORITHM`** | Prev / Next **Section** when pattern size ≠ `FULL`; otherwise cycles Mode |
| **`ENV`** | Toggle **Memorize Mode** (hides keys; wrong key reveals right key!) |
| **`LFO`** | Toggle **Woodblock Metronome** (accented 4/4 click + beat LED + 4-dot top bar) |
| **`ARP`** | Open / close **Practice & Patterns** page (also shows Total ★, Simon Best, Streak) |
| **`FX`** | Open / close **Sound, Sustain, Chords & Stickers** page |
| **`SEQ`** | Open / close **My Recordings** page (also shows Custom Songs loaded `N/16`) |
| **`GLO`** | Open / close **Bluetooth MIDI, Duet Mode, Sleep Dim & Idle Wave** page |
| **`EDIT`** | Main view: **`KID LOUD`** vs. **`DYNAMIC`** velocity; on `FX` page: **Rainbow Stickers ON/OFF** |
| **`OCT-` / `OCT+`** | Shift keyboard octave (`-2 .. +2`; default `0` = `F3..G5`) |
| **`SAVE`** | Save all settings to flash (Stars, Recordings, and Custom Songs save automatically!) |

### Practice & Patterns Page (`ARP`)

| Control | Function |
|---|---|
| **`K1` / `SELECT` / `OCT-` / `OCT+`** | Move to Previous / Next musical section (`S1/N .. SN/N`) |
| **`K2` / `PRESETS`** | Pattern Size: **`FULL`**, **`SHORT`** (3–5n), **`MED`** (1 phrase), **`LONG`** (2 phrases), **`GROW`** (auto short → long on clean passes) |
| **`K3`** | On-Time Rhythm Alert: **`OFF`**, **`EASY`** (±42%), **`STRICT`** (±24%) |
| **`K4`** | Tempo (`50–160 BPM`) |
| **`SEL`** | Toggle **Repeat Pattern** (`ON` loops section / repeats Echo; `OFF` stops once) |

### Sound, Sustain & Chords Page (`FX`)

| Control | Function |
|---|---|
| **`K1`** | Toggle **Alert Sounds** (`ON`/`OFF` for wrong-key conga & off-beat claves cues) |
| **`K2` / `PRESETS`** | Switch among **19 voices** (Grand, **Concert Grand**, **Felt Piano**, **Toy Piano**, Bright, E.Grand, Honky-Tonk, Rhodes, FM EP, Harpsichord, Clavinet, Celesta, Music Box, Glockenspiel, Vibraphone, Marimba, Xylophone, Organ, Harp) |
| **`K3`** | Adjust Default Sustain (`OFF` .. `3.0s`) |
| **`K4`** | Toggle **Gentle Backing Chords** (`ON`/`OFF`) — soft Rhodes accompaniment on strong notes |
| **`SEL`** | Toggle **Next-Key Half-Bright Hint** (`ON`/`OFF`) |
| **`EDIT`** | Toggle **Rainbow Key Stickers** (`ON`/`OFF`) |

### Bluetooth, Duet & Power Page (`GLO`)

| Control | Function |
|---|---|
| **`K1` / `SELECT`** | Pick scanned Bluetooth MIDI device (Central mode) |
| **`K2` / `PRESETS`** | **Duet Companion Voice** for external MIDI keyboards (CME Xkey): `OFF`, `RHODES`, `HARP`, `PIANO`, `VIBES`, `MARIMBA`, `ORGAN` |
| **`K3`** | **Auto-Dim Sleep Timer:** `OFF`, `2m`, `5m` (default), `10m` (wakes on any touch or MIDI) |
| **`K4`** | **Idle Key Wave Attract Mode:** `ON`/`OFF` (gentle LED wave after 15s idle) |
| **`SAVE`** | Connect to selected BLE MIDI keyboard |
| **`SEL`** | Turn Bluetooth MIDI radio `ON`/`OFF` |

---

## LED Guide

* **Bright White Key LED:** Current target key to press (or currently playing key in Demo/Echo/Finish/Simon).
* **Half-Bright (Mid) White Key LED:** Next upcoming key in Learn & Demo modes.
* **Fast Bright Flash on `SEL` + `PLAY` Green:** Played the right key!
* **`PLAY` Red Flash:** Wrong key pressed or off-beat timing alert (`TOO FAST!` / `TOO SLOW!`).
* **Idle Wave:** After 15 seconds idle, a soft light wave glides back and forth across the 27 keys.
* **`ENV` Lit:** Memorize Mode is ON.
* **`LFO` Pulsing:** Metronome is ON (bright on beat 1, mid on beats 2–4).

---

## Star Progress & Simon Says Scoring

* **1 Star (★☆☆):** Finish any full song in `LEARN`, `ECHO`, or `FINISH` mode.
* **2 Stars (★★☆):** Finish cleanly (0 wrong keys) with ≥70% on-time notes.
* **3 Stars (★★★):** Finish cleanly in **Memorize Mode (`ENV`)**!
* **Simon Says:** Starts at 1 note, grows +1 note per cleared round (up to 32 notes), saves high score to flash.

---

## MIDI, Bluetooth MIDI & SysEx Companion Protocol

* **Channels 1–15 (Musical Performance):**
  * Note On/Off, CC 64 Sustain, Program Change, CC 120/123 All Notes Off.
  * When **Duet Mode** (`GLO → K2`) is active, incoming external MIDI plays the chosen companion voice on internal Ch 3 without interfering with the child's piano voice!
* **Channel 16 (Two-Way FM-1 Panel Sync):**
  * **Note On/Off `0..13`:** All 14 panel buttons (`0 FX`..`13 OCT+`).
  * **CC `16..22`:** Relative encoders (`64 + delta`: `16 SELECT`..`22 K4`).
  * **CC `7`:** Master volume knob (`0..127`).
* **SysEx Companion Protocol (`F0 7D 4C 4B <cmd> ... F7`, USB MIDI & Emulator):**
  * `0x01` **PING:** Returns protocol version, occupied custom slot bitmask, recording note counts, Simon best, total stars.
  * `0x02` **UPLOAD_SONG:** Writes a custom song (slot `0..15`, BPM/2, icon, 16-char title, up to 96 note/dur pairs) to flash `OBJ_CUSTOM0..3`.
  * `0x03` **DELETE_SONG:** Clears custom slot `0..15`.
  * `0x04` **GET_REC:** Streams recorded events (`dt_ms`, `note`, `vel`) of slot `0..3` for `.mid` / `.wav` export in the online app.
  * `0x05` **GET_STARS:** Returns Simon best, best streak, and per-song star array.

---

## Compatibility & Upgrading

* **Flash chips:** Supports both **Puya `P25Q80` (`0x856014`)** and **UC25HQ80 (`0xB36014`)** in both the firmware and the Felucca update loader.
* **Upgrading from v1.0 / v1.1:** Settings migrate automatically (`LKY1`/`LKY2` → `LKY3`) while keeping all 4 recordings intact.
