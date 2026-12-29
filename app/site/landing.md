# Little Keys

**Light-up piano teacher firmware and online companion app for the M-VAVE FM-1** — built for 3-year-olds, beginners, and parents teaching piano together.

* [**Play Online Now (Falling Notes + Song Composer + Bluetooth & USB MIDI)**](emu/) — runs the exact v{{VERSION}} firmware in your browser with a Synthesia-style **Falling Notes visualizer**, **Custom Song Composer & `.mid` uploader**, **`.mid`/`.wav` recording exporter**, **Star Dashboard**, full Bluetooth MIDI sync for the FM-1, and simultaneous external keyboards (like the CME Xkey 37 / Air in Duet Mode).
* [**Install on M-VAVE FM-1 (One-Click Web Installer)**](install/) — flashes `v{{VERSION}}` over USB in Chrome or Edge. Works on **both old (`P25Q80`) and new (`UC25HQ80`) FM-1 flash chips** and includes the Felucca update loader so you can always switch firmwares freely.
* [**Complete Manual & Controls Reference**](manual/) — full button/knob map, SysEx & MIDI Ch 16 protocol, and all 22 built-in songs.
* [Download firmware package (`{{PKG}}`)](firmware/{{PKG}})

![Learn mode with pixel icons and rainbow stickers](img/learn.png)
![Finish the Line call-and-response mode](img/finish.png)
![Simon Says ear-training memory game](img/simon.png)
![Practice sections, stars, and auto-grow patterns](img/practice.png)

---

## Every Feature: What It Does, How to Use It & When to Use It

### 1. On-Device Falling Notes Visualizer, Picture Icons & Rainbow Stickers
* **What it does:** Right on the FM-1's own 240×240 screen, rainbow-colored **Synthesia-style Falling Notes** drop directly onto the 27-key keyboard at 30 FPS (with upward rainbow trails when playing freely!), paired with **pixel-art picture icons** (bun, star, lamb, shark, bus, spider, cake…) and **classic rainbow dot stickers** (`C=Red`..`B=Pink`). Press **`HOME`** anytime to toggle between **Falling Notes** and **Classic Big-Note Card**! When connected to the online app over Bluetooth or USB MIDI, the giant browser Falling Notes screen automatically stays locked to your physical FM-1's song, tempo, play/stop, and current note!
* **How to use it:** On by default! Press **`HOME`** on the main screen to switch views, or **`FX` → `EDIT`** to toggle Rainbow Stickers.

### 2. Six Musical Modes (`SEL` Cycles Modes)
* **`LEARN`:** Lights the current key **full bright** and the next key **half bright**, waits patiently, flashes `SEL` & `PLAY` green fast when played right, and awards **1–3 Stars (★)** when you finish!
* **`DEMO`:** Auto-plays the song at your tempo while lighting the current key **full bright** and the next key **half bright**.
* **`ECHO` (Listen & Repeat):** Plays the current pattern once (`LISTEN...`), pauses (`YOUR TURN!`), and lets your child repeat it (loops or grows longer automatically!).
* **`FINISH` (Call-and-Response "Finish the Line"):** Perfect for 3-year-olds on Day 1! The FM-1 plays the lead-in of each phrase and stops on the final punchline note (**`FINISH IT!`**), lighting that key for your child to poke (like *"Hot… cross… **BUNS!**"*).
* **`SIMON` ("Simon Says" Ear-Training Game):** Starts with 1 glowing note, adds `+1` note every round you repeat cleanly from memory, reveals the right key if you miss, and saves your **high score (`BEST`)** to flash!
* **`FREE`:** Open piano play with all 19 dry & sculpted voices.

### 3. Gentle Backing Chords & 19 Dry/Sculpted Piano Voices (`FX` Page)
* **What it does:** 19 clean, zero-FX voices — **Grand Piano**, sculpted stereo **Concert Grand**, warm mellow **Felt Piano**, sparkling **Toy Piano**, plus Bright Piano, Electric Grand, Honky-Tonk, Rhodes EP, FM Electric, Harpsichord, Clavinet, Celesta, Music Box, Glockenspiel, Vibraphone, Marimba, Xylophone, Church Organ, and Harp.
* **Gentle Backing Chords (`FX → K4`):** Automatically plays soft Rhodes accompaniment chords underneath strong melody notes so a single toddler finger sounds like a full song!
* **Default Sustain (`K3`):** Holds every released note cleanly for `OFF` or `100ms – 3.0s` (default `500ms`) so quick pokes ring warmly. External MIDI sustain pedals (`CC 64`) also work.

### 4. Wrong-Key Alert, On-Time Rhythm Alert & Memorize Mode (`ENV`)
* **Wrong-Key Alert:** Plays a gentle low conga "oops" tap, flashes **`PLAY` RED**, and shows **`TRY <note>`**. Mute alert sound via `FX → K1`.
* **On-Time Rhythm Alert (`ARP → K3`):** **`OFF`**, **`EASY`** (±42%), or **`STRICT`** (±24%) — live feedback for **`ON TIME!`**, **`TOO FAST!`**, and **`TOO SLOW!`**.
* **Memorize Mode (`ENV`):** Hides guide LEDs (`?`) until a wrong key is pressed, immediately revealing the right key until played! Complete a song cleanly in Memorize mode for **3 Stars (★★★)**!

### 5. Shorter → Longer Patterns, Section Picker (`ARP`) & Woodblock Metronome (`LFO`)
* **Musical Patterns (`ARP → K2`):** `SHORT` (3–5 notes), `MED` (1 phrase), `LONG` (2 phrases), **`GROW`** (automatically grows longer after every 0-mistake pass!), or `FULL`. Jump between sections with `K1`, `OCT-`/`OCT+`, or `ALGO`.
* **Woodblock Metronome (`LFO`):** Crisp 4/4 accented woodblock click + pulsing `LFO` LED + 4-dot top bar indicator.
* **Star Progress & Streaks:** Every song tracks **0–3 persistent stars** (`1★` finish, `2★` clean + on-time, `3★` clean in Memorize mode), plus your **Simon Says best** and **longest streak** — saved automatically to flash!

### 6. Parent + Child Duet Mode (`GLO → K2`), Idle Key Wave & Sleep Timer
* **Duet Mode (`GLO → K2`):** Connect an external MIDI keyboard (like a **CME Xkey 37 / Air** via Bluetooth or USB) and pick a separate companion voice (`RHODES`, `HARP`, `PIANO`, `VIBES`, `MARIMBA`, `ORGAN`) so you can accompany your child live!
* **Idle Wave (`GLO → K4`):** After 15 seconds of stillness, a gentle breathing light wave glides across the 27 keys to invite little hands back to play.
* **Auto-Dim Sleep Timer (`GLO → K3`):** Automatically dims the screen and LEDs after `2m`, `5m` (default), `10m`, or `OFF` to save battery; wakes instantly on any key, knob, or MIDI touch.

### 7. Custom Song Composer, `.mid` Uploader & `.mid`/`.wav` Recording Export
* **16 Persistent Custom Song Slots:** In the [Online App](emu/), type a simple melody (`E4 D4 C4:4`) or drop any `.mid` file, preview it in the **Synthesia-style Falling Notes visualizer**, and upload straight into the FM-1's flash over USB MIDI (or into the browser emulator)!
* **4 Persistent Flash Recording Slots (`REC` / `SEQ`):** Record live playing, play back with lit keys, practice recordings in `LEARN`/`ECHO`, and export any slot from the online app as a shareable **`.mid`** or piano **`.wav`** audio file!

---

## Practical Learning Workflows for Kids (Ages 3+)

### Workflow 1: Day 1 — "Finish the Line" (Zero Frustration!)
1. Pick Song 1 (**Hot Cross Buns** — look for the bun picture!).
2. Press **`SEL`** until mode says **`FINISH`**, keep **Backing Chords ON** and **Sustain 500ms**, and press **`PLAY`**.
3. The FM-1 plays *"Hot… cross…"* and lights up the big red **`C4`** key (**`FINISH IT!`**). Your child pokes it to finish the line with a warm chord!

### Workflow 2: Week 1 — Rainbow Stickers + Light-Up Learn
1. Put matching red/orange/yellow/green/blue/purple/pink dot stickers on `C–B` of your FM-1.
2. Switch **`SEL`** to **`LEARN`**, optionally set **`ARP → K3` Timing = `OFF`** for relaxed pace, and press **`PLAY`**.
3. Watch the screen's color bar + lit physical key match the sticker! Earn your first **★** on the song card!

### Workflow 3: Week 2 — Echo + Auto-Grow + Memorize
1. Press **`ARP`** → set **`K2` = `GROW`** and **`K3` = `EASY`**.
2. Return **`HOME`**, set **`SEL`** to **`ECHO`**, press **`PLAY`**. Listen once, then repeat — every clean pass automatically unlocks a longer section!
3. Ready for **★★★**? Tap **`ENV`** (Memorize) + **`LFO`** (Metronome) to build real ear memory & rhythm!

### Workflow 4: Parent + Child Jam (Online Falling Notes + FM-1 + CME Xkey Duet)
1. Open the [**Online App**](emu/) in Chrome/Edge and click **Switch on**.
2. Connect your **FM-1** over Bluetooth or USB MIDI and plug in a **CME Xkey 37 / Air**.
3. On the FM-1, press **`GLO`** and turn **`K2`** to **`RHODES`** (or **`HARP`**) for **Duet Mode**.
4. Start the **Falling Notes Visualizer** on screen: your child follows the rainbow bars on the FM-1 while you play warm Rhodes chords alongside them on the Xkey!

---

## Hardware & Online Setup

* **Old & New Hardware Compatible:** Supports both original **Puya `P25Q80` (`0x856014`)** and newer **AliExpress `UC25HQ80` (`0xB36014`)** FM-1 flash chips, both LCD panel revisions, and ships with the Felucca update loader.
* **Flashing:** Connect FM-1 via USB → open [**Install on FM-1**](install/) in Chrome or Edge → click **Connect** → click **Install**.
* **Upgrading from v1.0 / v1.1:** All saved settings (`LKY1`/`LKY2` → `LKY3`) and all 4 recording slots (`LKR1`) carry over automatically.
