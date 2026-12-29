# Little Keys

**Light-up piano teacher firmware and online web app for the M-VAVE FM-1** — built for 3-year-olds, beginners, and parents teaching piano together.

* [**Play Online Now (Browser + Bluetooth & USB MIDI)**](emu/) — runs the exact firmware in your browser with full Bluetooth MIDI sync for the FM-1 (keys, knobs, and buttons) plus external keyboards like the CME Xkey 37 / Air.
* [**Install on M-VAVE FM-1 (One-Click Web Installer)**](install/) — flashes `v{{VERSION}}` over USB in Chrome or Edge. Works on **both old (`P25Q80`) and new (`UC25HQ80`) FM-1 flash chips** and includes the Felucca update loader so you can always switch firmwares freely.
* [**Complete Manual & Controls Reference**](manual/) — full button/knob map, MIDI Ch 16 protocol, and all 22 songs.
* [Download firmware package (`{{PKG}}`)](firmware/{{PKG}})

![Learn mode lighting the next key](img/learn.png)
![Practice sections and auto-grow patterns](img/practice.png)
![Memorize mode hiding keys until a mistake](img/memorize.png)
![Wrong-key alert revealing the right key](img/wrong-key.png)

---

## Every Feature: What It Does, How to Use It & When to Use It

### 1. Light-Up Learn Mode (`MODE: LEARN`)
* **What it does:** Lights up the key to press **full bright** (and optionally the *upcoming* key **dim**), waits patiently until the child presses the right key, plays the note, and advances through the song with a celebration chime at the end.
* **How to use it:** Turn **`K1`** (or **`SELECT`**) to pick a song, make sure the top-left badge says **`LEARN`** (press **`SEL`** to cycle modes), and press **`PLAY`**.
* **When to use it:** Day one with a 3-year-old or beginner! Removes reading and frustration — one finger poking the bright light builds instant confidence.

### 2. Wrong-Key Alert
* **What it does:** When the wrong key is pressed during `LEARN` or `ECHO`, Little Keys plays a gentle low conga "oops" tap, flashes the **`PLAY` button RED**, highlights the wrong key in red on screen, and displays **`OOPS! TRY <note>`**.
* **How to use it:** Active automatically during `LEARN` and `ECHO`. You can mute the audio tap while keeping visual/LED alerts by pressing **`FX`** and turning **`K1`** (`ALERT SND OFF`).
* **When to use it:** Whenever you want immediate, gentle feedback that a different key is needed — without harsh buzzers.

### 3. On-Time Rhythm Alert (`OFF` / `EASY` / `STRICT`)
* **What it does:** Checks each note’s timing against the song’s rhythm and tempo (`BPM`). Shows **`ON TIME!`** (green), **`TOO FAST!`** (gold + soft claves tap), or alerts live with **`TOO SLOW!`** (red + claves tap + red `PLAY` flash) if you fall behind the beat.
* **How to use it:** Press **`ARP`** to open **Practice & Patterns**, then turn **`K3`** to choose **`EASY`** (±42% kid-friendly window), **`STRICT`** (±24% tighter window), or **`OFF`** (untimed free pace). Adjust speed anytime with **`K4`** (`50–160 BPM`).
* **When to use it:** Use **`OFF`** on day one so toddlers can hunt for keys at their own speed; switch to **`EASY`** once they recognize the melody; graduate to **`STRICT`** to lock in steady rhythm.

### 4. Memorize Mode (`ENV` Button)
* **What it does:** Hides the guide LEDs and displays **`?`** on screen so you play from memory. If you press a wrong key, Little Keys **immediately reveals the right key** (lights its physical LED full bright and shows the note on screen) until you play it, then hides again for the next note.
* **How to use it:** Press **`ENV`** anytime to toggle **`MEMORIZE ON / OFF`** (the `ENV` LED stays lit while active). Works in both `LEARN` and `ECHO` modes.
* **When to use it:** As soon as a child can play a short phrase with lights — flip `ENV` on to turn "follow the light" into real musical memory!

### 5. Shorter → Longer Patterns & Section Navigation (`ARP` Practice Page)
* **What it does:** Every built-in song is split along its real musical phrases (not random cuts). Choose how much of the song to practice and jump freely between sections:
  * **`SHORT` (3–5 notes):** Bite-sized mini-phrases (e.g., *Hot Cross Buns*: `E–D–C`, then `C–C–C–C`, then `D–D–D–D`).
  * **`MED` (1 full phrase):** Complete 6–8 note musical lines (e.g., *"Twinkle, twinkle, little star"*).
  * **`LONG` (2 phrases):** Half-song memory chains (~12–16 notes).
  * **`GROW` (Auto-progressive):** Starts short (`SHORT`), and every time you play the pattern with **0 mistakes**, it automatically expands longer (`SHORT → MED → LONG → FULL`). If you make a mistake, it repeats the same length until clean!
  * **`FULL`:** Entire song from start to finish.
* **How to use it:** Press **`ARP`** to open **Practice & Patterns**. Turn **`K2`** to pick pattern size (`FULL`/`SHORT`/`MED`/`LONG`/`GROW`). Turn **`K1`** or press **`OCT-` / `OCT+`** to move between sections (`S1/5`, `S2/5`, …) — or turn **`ALGO`** right from the main screen!
* **When to use it:** Any time a full song feels overwhelming, or when one middle section needs extra practice before putting the whole song together.

### 6. Echo Mode — Listen & Repeat (`MODE: ECHO`)
* **What it does:** Plays the current section **once** (`LISTEN TO PATTERN...`) with lights and sound, pauses on the beat (`YOUR TURN!`), and waits for the child to repeat that exact pattern. When finished, it repeats automatically (or grows longer in `GROW` mode!).
* **How to use it:** Press **`SEL`** on the main screen until the mode badge says **`ECHO`**, then press **`PLAY`**. Toggle auto-repeat on/off with **`SEL`** inside the `ARP` Practice page.
* **When to use it:** Classic "call and response" ear training! Pair **`ECHO` + `GROW` + `ENV` (Memorize)** so the piano demonstrates a 3-note pattern once, then hides the lights while the child echoes it back and unlocks longer patterns!

### 7. Woodblock Metronome (`LFO` Button)
* **What it does:** Plays crisp, dry woodblock clicks (accented beat 1 + beats 2–4) on a dedicated percussion channel that never cuts off piano sustain. The **`LFO` button LED** pulses on every beat and a 4-dot beat indicator lights across the top bar.
* **How to use it:** Press **`LFO`** anytime to toggle the metronome on/off; turn **`K4`** to set tempo (`50–160 BPM`). Works in `LEARN`, `ECHO`, `DEMO`, `FREE`, and `REC`.
* **When to use it:** Whenever practicing steady timing or clapping/counting "1–2–3–4" together before playing.

### 8. 16 Dry Piano & Mallet Voices + Adjustable Default Sustain (`FX` Page)
* **What it does:** 16 clean, recognizable instruments (Grand Piano, Bright Piano, Electric Grand, Honky-Tonk, Rhodes EP, FM Electric, Harpsichord, Clavinet, Celesta, Music Box, Glockenspiel, Vibraphone, Marimba, Xylophone, Church Organ, Harp) with **zero reverb/chorus clutter**.
* **Default Sustain (`K3`):** Holds every released note cleanly for `OFF` or `100ms – 3.0s` (default `500ms`), so quick toddler pokes sound warm and musical instead of choppy. External MIDI sustain pedals (`CC 64`) also work.
* **How to use it:** Turn **`K2`** (`PRESETS`) for voice, **`K3`** for sustain, or press **`FX`** for the dedicated Sound & Sustain view (also lets you toggle Next-Key dim hint with `SEL` and Alert Sounds with `K1`).

### 9. 4 Persistent Flash Recording Slots (`REC` & `SEQ`)
* **What it does:** Records live playing from the FM-1 keys or an external Bluetooth/USB MIDI keyboard, saves automatically to flash across power-offs, and lets you play recordings back with lit keys **or** practice your own recordings in `LEARN` / `ECHO` mode!
* **How to use it:** Press **`REC`** (arms with no dead silence until the first note), play, then press **`REC`** again to save. Press **`SEQ`** to choose slots `1–4` (`K1`), play (`PLAY`), or clear (`SEL`).
* **When to use it:** Record a parent’s custom song for the child to learn via lights, or save your child’s own musical inventions!

### 10. Bluetooth MIDI & External Keyboards (FM-1 + CME Xkey + Online App)
* **What it does:** Full **Peripheral + Central Bluetooth MIDI** (`FM-1 XXXX`) plus USB MIDI. Connect an iPad/Mac/phone to the FM-1, connect a Bluetooth MIDI keyboard directly to the FM-1 (`GLO` page), **or** connect your FM-1 + a USB/BLE keyboard (like a **CME Xkey 37 / Air**) simultaneously in the [Online Web App](emu/)!
* **Full Knob & Button Sync:** Little Keys sends and receives all 14 buttons, 7 encoders, and MASTER volume on **MIDI Channel 16**, keeping Channels 1–15 completely clean for external keyboards like the CME Xkey.

---

## Practical Learning Workflows for Kids (Ages 3+)

### Workflow 1: First 5 Minutes (Total Beginner)
1. Pick Song 1 (**Hot Cross Buns** — only 3 keys: `E4`, `D4`, `C4`).
2. Keep Mode on **`LEARN`**, Pattern on **`FULL`**, Sustain at **`500ms`**, and `EDIT` on **`KID LOUD`** (every gentle poke plays clearly).
3. Optional: Press **`ARP`** → set **`K3` Timing = `OFF`** for the very first session so there is zero time pressure.
4. Press **`PLAY`**. Sing *"Hot… cross… buns!"* while your child pokes the bright white key. Celebrate the chime!

### Workflow 2: Call-and-Response Memory Game (Short → Longer!)
1. Pick a familiar song like **Twinkle Twinkle** or **Mary Had a Lamb**.
2. Press **`ARP`** → turn **`K2`** to **`GROW`** (auto-progressive short → long) and **`K3`** to **`EASY`** timing.
3. Press **`HOME`**, press **`SEL`** twice to select **`ECHO`**, and press **`PLAY`**.
4. The FM-1 plays the first 3–4 notes once → **`YOUR TURN!`** → child repeats them.
5. Every clean pass automatically unlocks a longer section (`4 → 7 → 14 → Full Song`)!
6. Ready for a challenge? Tap **`ENV`** (**Memorize ON**) so keys stay hidden during `YOUR TURN!` and only light up if they need a hint!

### Workflow 3: Rhythm & Steady Beat Practice
1. Slow the tempo down with **`K4`** to **`72–84 BPM`**.
2. Press **`LFO`** to start the **woodblock metronome** — tap knees together on the bright beat 1 click.
3. Practice one tricky middle phrase by pressing **`ARP`** → **`K2` = `MED`** → **`OCT+`** to pick Section 2 or 3 → **`PLAY`** (it loops that section automatically!).

### Workflow 4: Parent + Child Setup with Online App + CME Xkey + FM-1
1. Open the [**Online App**](emu/) in Chrome or Edge and click **Switch on**.
2. Click **Connect Bluetooth MIDI** and select your **FM-1** (`FM-1 XXXX`).
3. Plug in a **CME Xkey 37** (or connect an **Xkey Air** over Bluetooth) and click **Enable USB / OS MIDI**.
4. Keep **Pass Xkey / external MIDI keyboards through to FM-1** checked:
   * Your child plays the light-up FM-1 (or follows the big screen on a tablet/laptop) while you demonstrate or accompany on the Xkey — both play smoothly into the piano with zero knob interference!
   * Turning any knob or pressing `PLAY` / `ENV` / `LFO` / `ARP` on the physical FM-1 stays synced in real time on screen!

---

## Hardware & Online Setup

### Flashing to Your M-VAVE FM-1 (Old & New Hardware)
* Works on **both** original **Puya `P25Q80` (`0x856014`)** and newer **AliExpress `UC25HQ80` (`0xB36014`)** FM-1 units, as well as both old and new LCD panel revisions.
* Installs cleanly over USB from stock **V14 / V15 / V16** or any community firmware, and ships with the Felucca update loader so you can always flash back or update later.
* **Steps:** Connect FM-1 via USB → open [**Install on FM-1**](install/) in Chrome or Edge → click **Connect** → click **Install**.
* **Upgrading from an earlier Little Keys build:** Your saved song, voice, sustain, tempo, and all 4 recording slots carry over automatically.

### Running Online (No Hardware Needed — or With Any MIDI Keyboard)
* Open [**Play Online**](emu/) in any modern browser and click **Switch on**.
* Click/tap keys on screen, use your computer keyboard (`Q–I`, `A–K`, `1–0`), or connect a **Bluetooth MIDI** or **USB MIDI** device (M-VAVE FM-1, CME Xkey, etc.).
