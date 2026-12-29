// made by tools/build.py: the emulator's parts (fm1.toml emu) and the app's own part of the page
import { compose } from "./parts/parts.js";
import * as midi from "./parts/midi.js";
import * as own from "./app_own.js?v=1.1";
export const { attach, message } = compose({ midi }, own, { id: "littlekeys", name: "LITTLEKEYS", backupExt: "bak" });
