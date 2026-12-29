# Little Keys v2.0 — Light-Up Piano Teacher for M-VAVE FM-1

**Little Keys** turns the M-VAVE FM-1 into a toddler- and beginner-friendly light-up piano teacher — paired with an online browser companion app featuring Falling Notes, Custom Song Composer, `.mid`/`.wav` recording export, and full Web Bluetooth + USB MIDI support.

* **Site & Kid Learning Guides:** https://fm1.roomtolearn.org/
* **Play Online (Falling Notes + Composer + BLE/USB MIDI):** https://fm1.roomtolearn.org/emu/
* **One-Click Web Installer:** https://fm1.roomtolearn.org/install/
* **Full Manual:** https://fm1.roomtolearn.org/manual/

![Little Keys on FM-1](docs/img/card.png)

## Highlights (v2.0)

* **On-Device Synthesia Falling Notes Visualizer (240×240 TFT @ 30 FPS):** Rainbow-colored notes fall directly onto the 27-key on-screen keyboard during Learn, Demo, Echo & Finish-the-Line (with rising rainbow trails in Free Play, and **`HOME`** toggles between Falling Notes & Classic Big-Note Card). Syncs live over Bluetooth & USB MIDI to the online Falling Notes visualizer!
* **22 Built-In Kid Songs + 16 Uploadable Custom Song Slots** (`F3–G5`, no octave shifting needed) with real musical phrase splits, **12×12 pixel-art picture icons**, and **Rainbow Key Stickers** (`C=Red..B=Pink`) for non-reading toddlers.
* **6 Interactive Modes (`SEL`):** **Learn**, **Demo** (current key bright + next key half-bright), **Echo** (listen & repeat), **Finish the Line** (call-and-response punchline notes), **Simon Says** (ear-training memory game with high score), and **Free Play**.
* **19 Dry & Sculpted Piano/Mallet Voices** (Grand, stereo **Concert Grand**, mellow **Felt Piano**, sparkling **Toy Piano**, plus 15 GM keys/mallets) on Sonivox EAS with **zero reverb/chorus clutter**, **Gentle Backing Chords**, and **Adjustable Default Sustain** (`OFF` to `3.0s`).
* **Wrong-Key & On-Time Rhythm Alerts**, **Memorize Mode (`ENV`)** (reveal-on-mistake), **Short → Long / Auto-Grow Patterns (`ARP`)**, **Woodblock Metronome (`LFO`)**, and **Persistent 1–3 ★ Star Progress**.
* **Parent + Child Duet Mode (`GLO → K2`):** Link a **CME Xkey 37 / Air** or any MIDI keyboard over Bluetooth or USB MIDI and assign it a separate companion voice (Rhodes, Harp, Vibes, etc.) while your child plays the FM-1!
* **Idle Key Wave Attract Mode & Auto-Dim Sleep Timer (`GLO → K3/K4`):** Gentle light wave after 15s idle and configurable `2m/5m/10m` backlight sleep.
* **Online Companion App:** Synthesia-style **Falling Notes** canvas, **Custom Song Composer & `.mid` uploader** (SysEx), **`.mid` & `.wav` Recording Exporter**, **Star Dashboard**, Web Bluetooth MIDI, and two-way Ch 16 FM-1 panel sync.
* **Old & New Hardware Compatible:** Supports both original Puya `P25Q80` (`0x856014`) and newer `UC25HQ80` (`0xB36014`) flash chips, both LCD panel revisions, and includes the Felucca update loader.

## Building from Source

```sh
git clone --recursive https://github.com/hsingh23/fm1-littlekeys.git
cd fm1-littlekeys
./build.sh --host                    # Host simulator & 118 automated checks
./build.sh --web                     # Browser emulator (WASM)
./build.sh --release 2.0             # Release firmware .fwsc (needs Docker + AC79 SDK blobs)
python3 base/tools/make_site.py app app/build/littlekeys-2.0.fwsc 2.0 _site

# Unit tests of the firmware logic and the web app: no submodule, no packages
cc -std=gnu11 -I tests/unit -I app -I app/dsp tests/unit/engine_test.c -o /tmp/lk_test && /tmp/lk_test
node --test tests/unit/app.test.mjs
```

## License & Credits

* Firmware & online app extension: **MPL-2.0** (see [LICENSE](LICENSE)).
* Built on [tidelands/fm1-base](https://github.com/tidelands/fm1-base) and `felucca-bsp` (MPL-2.0).
* Dry piano/mallet synth voices: **Sonivox EAS** General MIDI wavetable engine (Apache-2.0), adapted via [charlesvestal/fm1-ctl](https://github.com/charlesvestal/fm1-ctl).
