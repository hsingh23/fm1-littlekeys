# Little Keys — Light-Up Piano Teacher for M-VAVE FM-1

**Little Keys** turns the M-VAVE FM-1 into a toddler- and beginner-friendly light-up piano teacher — and also runs directly in your browser with full Web Bluetooth MIDI and USB MIDI support.

* **Site & Kid Learning Guides:** https://kids-fm1.harshly.org/
* **Play Online (Browser + Bluetooth & USB MIDI):** https://kids-fm1.harshly.org/emu/
* **One-Click Web Installer:** https://kids-fm1.harshly.org/install/
* **Full Manual:** https://kids-fm1.harshly.org/manual/

![Little Keys on FM-1](docs/img/card.png)

## Highlights

* **22 Built-In Kid Songs** arranged inside the FM-1's 27 physical keys (`F3–G5`, no octave shifting needed) with real musical phrase splits.
* **16 Dry Piano, Keyboard & Mallet Voices** powered by Sonivox EAS (reverb & chorus stripped at compile time for clean, dry piano tones) + **Adjustable Default Sustain** (`OFF` to `3.0s`).
* **Wrong-Key & On-Time Rhythm Alerts** (`OFF` / `EASY` / `STRICT`): audio, screen, and red `PLAY` LED alerts for wrong keys, too fast, and live too slow detection.
* **Memorize Mode (`ENV`):** Hides guide lights until a wrong key is pressed, immediately revealing the right key until played.
* **Shorter → Longer Patterns & Section Picker (`ARP`):** Practice `SHORT` (3–5 notes), `MED` (1 phrase), `LONG` (2 phrases), `GROW` (automatically grows longer after every clean pass), or `FULL`, and move freely between sections.
* **Echo Mode (`SEL` → `ECHO`):** Plays the pattern once (`LISTEN`), pauses (`YOUR TURN!`), and lets you repeat it (with optional auto-loop or progressive growth).
* **Woodblock Metronome (`LFO`):** 4/4 accented woodblock click + pulsing `LFO` LED & 4-dot screen indicator.
* **4 Persistent Flash Recording Slots (`REC` / `SEQ`):** Record from the FM-1 or external MIDI; play back with lit keys or practice recordings in Learn/Echo mode.
* **Full Bluetooth MIDI & USB MIDI:** Peripheral + Central BLE MIDI on the FM-1; full two-way button/knob/key sync on MIDI Ch 16; works simultaneously with external keyboards like the CME Xkey 37 / Air in the online app.
* **Old & New Hardware Compatible:** Supports both original Puya `P25Q80` (`0x856014`) and newer `UC25HQ80` (`0xB36014`) flash chips, both LCD panel revisions, and includes the Felucca update loader so you can install from stock V14/V15/V16 or any other firmware and switch back anytime.

> **Note:** Little Keys keeps its own settings and 4 recording slots in flash and does not read projects or samples created by other FM-1 firmwares.

## Building from Source

```sh
git clone --recursive https://github.com/hsingh23/fm1-littlekeys.git
cd fm1-littlekeys
./build.sh --host                    # Host simulator
./build.sh --web                     # Browser emulator (WASM)
./build.sh --release 1.0             # Release firmware .fwsc (needs Docker + AC79 SDK blobs)
python3 base/tools/make_site.py app app/build/littlekeys-1.0.fwsc 1.0 _site
```

## License & Credits

* Firmware & online app extension: **MPL-2.0** (see [LICENSE](LICENSE)).
* Built on [tidelands/fm1-base](https://github.com/tidelands/fm1-base) and `felucca-bsp` (MPL-2.0, originally from Felucca by Leo Kuroshita / Hügelton Instruments and Charles Vestal).
* Dry piano/mallet synth voices: **Sonivox EAS** General MIDI wavetable engine (Apache-2.0), adapted via [charlesvestal/fm1-ctl](https://github.com/charlesvestal/fm1-ctl).
