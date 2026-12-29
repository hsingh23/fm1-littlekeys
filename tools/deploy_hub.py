#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Automated deploy & update script for The Firmware Hub (https://thefirmwarehub.com).

Remembers your prior submission answers in .fmhub-submit.json (gitignored so the
private status key `k` is never committed to Git), updates version/identity fields
automatically from the latest release, validates fmhub.json & GitHub release assets,
updates the submission via /api/submit/new (no duplicates for the same repo), syncs
the `verify` token into fmhub.json if needed, and triggers /api/submit/recheck when
already confirmed.

Usage:
  ./tools/deploy_hub.py                     # Validate, update/submit latest release, print status
  ./tools/deploy_hub.py --status            # Check current Firmware Hub status & check items
  ./tools/deploy_hub.py --recheck           # Trigger an immediate hub recheck
  ./tools/deploy_hub.py --confirm <CODE|URL># Confirm email address using link or code from mail
  ./tools/deploy_hub.py --dry-run           # Validate & print payload without sending
  ./tools/deploy_hub.py --how "..."         # Override the "How you tested it" field
  ./tools/deploy_hub.py --notes "..."       # Override the "Anything Sven should know" field
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FMHUB_JSON = ROOT / "fmhub.json"
STATE_FILE = ROOT / ".fmhub-submit.json"
HUB_BASE = "https://thefirmwarehub.com"

ALLOWED_FMHUB_KEYS = {
    "displayname", "what", "author", "kinds", "play", "editor", "cheat",
    "video", "image", "color", "sounds", "devices", "smk37", "verify",
}

DEFAULT_ANSWERS = {
    "source": "open",
    "device": "fm1",
    "device_other": "",
    "link": "",
    "price": "",
    "cdesc": "",
    "repo": "https://github.com/hsingh23/fm1-littlekeys",
    "name": "Little Keys",
    "author": "Harsh Singh",
    "email": "littlekeys@roomtolearn.org",
    "desc": "",
    "features": "",
    "challenge": False,
    "tested": True,
    "rights": True,
    "how_template": (
        "Installed from 6snowflake7 (FM-1_867) to Little Keys and back to "
        "6snowflake7 (FM-1_867) over USB MIDI, then upgraded cleanly to {version} "
        "({ident}) on a real FM-1 (live USB MIDI, SysEx, and BLE MIDI verified)."
    ),
    "notes": (
        "Built on tidelands/fm1-base and felucca-bsp (MPL-2.0) with dry & sculpted "
        "piano/mallet voices from Sonivox EAS (Apache-2.0, via charlesvestal/fm1-ctl). "
        "Supports both Puya P25Q80 (0x856014) and UC25HQ80 (0xB36014) flash chips, "
        "old & new LCD panels, and includes the Felucca update loader."
    ),
    "id": "",
    "k": "",
    "verify": "",
}


def run(cmd: list[str], check: bool = True) -> str:
    p = subprocess.run(cmd, cwd=ROOT, text=True, capture_output=True)
    if check and p.returncode != 0:
        raise RuntimeError(f"Command failed ({' '.join(cmd)}): {p.stderr.strip() or p.stdout.strip()}")
    return p.stdout.strip()


def hub_request(method: str, path: str, body: dict | None = None) -> dict:
    url = HUB_BASE + path
    headers = {"X-Hub": "1", "User-Agent": "LittleKeys-DeployHub/2.0"}
    data = None
    if body is not None:
        headers["Content-Type"] = "application/json"
        data = json.dumps(body).encode("utf-8")
    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=30) as resp:
            raw = resp.read().decode("utf-8")
            return json.loads(raw) if raw else {}
    except urllib.error.HTTPError as e:
        raw = e.read().decode("utf-8", errors="replace")
        try:
            err = json.loads(raw)
        except Exception:
            err = {"ok": False, "error": f"HTTP {e.code}: {raw[:300]}"}
        err.setdefault("http_status", e.code)
        return err


def load_state() -> dict:
    st = dict(DEFAULT_ANSWERS)
    if STATE_FILE.exists():
        st.update(json.loads(STATE_FILE.read_text()))
    return st


def save_state(st: dict) -> None:
    STATE_FILE.write_text(json.dumps(st, indent=2) + "\n")


def detect_release(repo_url: str, version_arg: str | None, ident_arg: str | None) -> tuple[str, str, list[str]]:
    slug = repo_url.rstrip("/").split("github.com/")[-1]
    tag = version_arg
    assets: list[str] = []
    try:
        if tag:
            raw = run(["gh", "release", "view", tag, "--repo", slug, "--json", "tagName,assets"])
        else:
            raw = run(["gh", "release", "view", "--repo", slug, "--json", "tagName,assets"])
        info = json.loads(raw)
        tag = info["tagName"]
        assets = [a["name"] for a in info.get("assets", [])]
    except Exception as e:
        if not tag:
            raise RuntimeError(f"Could not detect latest GitHub release for {slug}: {e}")

    ident = ident_arg
    if not ident:
        # Derive from app/fm1.toml id_prefix + version (matches fm1-base --release X.Y)
        toml_txt = (ROOT / "app/fm1.toml").read_text()
        m_pfx = re.search(r'id_prefix\s*=\s*"([^"]+)"', toml_txt)
        m_ver = re.match(r"v?(\d+)\.(\d+)(?:\.(\d+))?", tag)
        if m_pfx and m_ver:
            maj, mn, pat = int(m_ver.group(1)), int(m_ver.group(2)), int(m_ver.group(3) or 0)
            ident = f"{m_pfx.group(1)}{maj:02d}{mn:02d}{pat:02d}"
        else:
            ident = "FM-1_unknown"
    return tag, ident, assets


def validate_repo_and_fmhub(repo_url: str, assets: list[str]) -> dict:
    if not FMHUB_JSON.exists():
        raise RuntimeError(f"Missing {FMHUB_JSON}")
    fm = json.loads(FMHUB_JSON.read_text())

    bad_keys = sorted(set(fm.keys()) - ALLOWED_FMHUB_KEYS)
    if bad_keys:
        raise RuntimeError(f"fmhub.json has disallowed keys: {bad_keys}")
    if len(fm.get("what", "")) > 300:
        raise RuntimeError(f"fmhub.json 'what' is {len(fm['what'])} chars (max 300)")
    img = fm.get("image")
    if img and not (ROOT / img).exists():
        raise RuntimeError(f"fmhub.json image does not exist locally: {img}")
    if not any(a.endswith(".fwsc") for a in assets):
        raise RuntimeError(f"Latest GitHub release has no .fwsc asset (found: {assets})")

    # Check live URLs in fmhub.json
    for k in ("play", "cheat", "editor"):
        u = fm.get(k)
        if not u:
            continue
        req = urllib.request.Request(u, method="HEAD", headers={"User-Agent": "LittleKeys-DeployHub/2.0"})
        try:
            with urllib.request.urlopen(req, timeout=15) as r:
                if r.status >= 400:
                    raise RuntimeError(f"fmhub.json '{k}' URL returned HTTP {r.status}: {u}")
        except Exception as e:
            raise RuntimeError(f"fmhub.json '{k}' URL check failed ({u}): {e}")

    # Check remote main fmhub.json matches local
    slug = repo_url.rstrip("/").split("github.com/")[-1]
    raw_url = f"https://raw.githubusercontent.com/{slug}/main/fmhub.json"
    try:
        with urllib.request.urlopen(raw_url, timeout=15) as r:
            remote_fm = json.loads(r.read().decode("utf-8"))
        if remote_fm != fm:
            print("warning: local fmhub.json differs from origin/main — push main so the hub sees latest metadata!")
    except Exception as e:
        print(f"warning: could not fetch remote fmhub.json ({e})")

    return fm


def ensure_verify_in_fmhub(verify: str) -> None:
    if not verify:
        return
    fm = json.loads(FMHUB_JSON.read_text())
    if fm.get("verify") == verify:
        return
    fm["verify"] = verify
    FMHUB_JSON.write_text(json.dumps(fm, indent=2) + "\n")
    print(f"Updated fmhub.json with verify code '{verify}' — committing and pushing to origin/main...")
    run(["git", "add", "fmhub.json"])
    run(["git", "commit", "-m", f"Update Firmware Hub verify token ({verify})"])
    run(["git", "push", "origin", "main"])


def print_status(sub: dict, sub_id: str, sub_k: str) -> None:
    print("\n=== The Firmware Hub Submission Status ===")
    print(f"  Name:      {sub.get('name')} ({sub.get('repo')})")
    print(f"  Status:    {sub.get('status')}  |  Confirmed: {sub.get('confirmed')}")
    print(f"  Verify:    {sub.get('verify')}")
    print(f"  Tested:    {sub.get('how')}")
    if sub.get("note"):
        print(f"  Sven note: {sub['note']}")
    chk = sub.get("check") or {}
    if chk:
        print(f"  Checked:   version={chk.get('version')} ident={chk.get('ident')}")
        for it in chk.get("items") or []:
            mark = "OK" if it.get("state") == "ok" else it.get("state", "?").upper()
            note = f" — {it['note']}" if it.get("note") else ""
            print(f"    [{mark}] {it.get('what')}{note}")
    print(f"  URL:       {HUB_BASE}/submit/status/?id={sub_id}&k={sub_k}")
    if sub.get("confirmed") is False:
        print(
            "\n  ACTION NEEDED: Open the confirmation email sent to your address and click the link\n"
            "  (or run: ./tools/deploy_hub.py --confirm '<link-or-code>')."
        )


def main() -> int:
    ap = argparse.ArgumentParser(description="Automated deploy/update to The Firmware Hub.")
    ap.add_argument("--version", help="Release tag (defaults to latest GitHub release, e.g. v2.0)")
    ap.add_argument("--ident", help="Firmware identity (auto-derived from app/fm1.toml + version)")
    ap.add_argument("--how", help="Override 'How you tested it' text")
    ap.add_argument("--notes", help="Override 'Anything Sven should know' text")
    ap.add_argument("--email", help="Override submission email address")
    ap.add_argument("--status", action="store_true", help="Only fetch and print current submission status")
    ap.add_argument("--recheck", action="store_true", help="Trigger /api/submit/recheck on existing submission")
    ap.add_argument("--confirm", metavar="CODE_OR_URL", help="Confirm submission email via code or full URL")
    ap.add_argument("--dry-run", action="store_true", help="Validate and show payload without submitting")
    args = ap.parse_args()

    st = load_state()

    # 1. Confirm flow (if user passes link or ?c= code from email)
    if args.confirm:
        val = args.confirm.strip()
        sub_id, sub_k, code = st.get("id", ""), st.get("k", ""), val
        if "://" in val or "?" in val:
            qs = urllib.parse.parse_qs(urllib.parse.urlparse(val).query)
            sub_id = qs.get("id", [sub_id])[0]
            sub_k = qs.get("k", [sub_k])[0]
            code = qs.get("c", [code])[0]
        if not (sub_id and sub_k and code):
            print("error: need id, k, and confirmation code c", file=sys.stderr)
            return 1
        res = hub_request("POST", "/api/submit/confirm", {"id": sub_id, "k": sub_k, "c": code})
        if not res.get("ok"):
            print(f"error: confirm failed: {res}", file=sys.stderr)
            return 1
        st["id"], st["k"] = sub_id, sub_k
        save_state(st)
        print("Email confirmed!")
        print_status(res["sub"], sub_id, sub_k)
        return 0

    # 2. Status-only flow
    if args.status:
        if not (st.get("id") and st.get("k")):
            print("error: no saved submission id/k in .fmhub-submit.json yet", file=sys.stderr)
            return 1
        res = hub_request("GET", f"/api/submit/status?id={urllib.parse.quote(st['id'])}&k={urllib.parse.quote(st['k'])}")
        if not res.get("ok"):
            print(f"error: status failed: {res}", file=sys.stderr)
            return 1
        print_status(res["sub"], st["id"], st["k"])
        return 0

    # 3. Recheck-only flow
    if args.recheck:
        if not (st.get("id") and st.get("k")):
            print("error: no saved submission id/k in .fmhub-submit.json yet", file=sys.stderr)
            return 1
        res = hub_request("POST", "/api/submit/recheck", {"id": st["id"], "k": st["k"]})
        if not res.get("ok"):
            print(f"error: recheck failed: {res}", file=sys.stderr)
            return 1
        print("Triggered immediate hub recheck!")
        print_status(res["sub"], st["id"], st["k"])
        return 0

    # 4. Full automated deploy/update flow
    if args.email:
        st["email"] = args.email
    if args.notes:
        st["notes"] = args.notes

    version, ident, assets = detect_release(st["repo"], args.version, args.ident)
    print(f"Detected GitHub release: {version}  (identity: {ident}, assets: {', '.join(assets)})")

    fm = validate_repo_and_fmhub(st["repo"], assets)
    print(f"Validated fmhub.json: displayname={fm['displayname']!r}, what={len(fm['what'])} chars, verify={fm.get('verify')!r}")

    how = args.how or st["how_template"].format(version=version, ident=ident)
    payload = {
        "source": st["source"],
        "link": st["link"],
        "price": st["price"],
        "cdesc": st["cdesc"],
        "device": st["device"],
        "device_other": st["device_other"],
        "repo": st["repo"],
        "name": st["name"],
        "author": st["author"],
        "email": st["email"],
        "desc": st["desc"],
        "features": st["features"],
        "challenge": bool(st["challenge"]),
        "tested": bool(st["tested"]),
        "rights": bool(st["rights"]),
        "how": how,
        "notes": st["notes"],
    }

    if args.dry_run:
        print("\n[DRY RUN] Payload for POST /api/submit/new:")
        print(json.dumps(payload, indent=2))
        return 0

    print(f"Submitting / updating {st['name']} ({version}) on The Firmware Hub...")
    res = hub_request("POST", "/api/submit/new", payload)
    if not res.get("ok"):
        print(f"error: /api/submit/new failed: {res}", file=sys.stderr)
        return 1

    sub_id = res["id"]
    sub_k = res["k"]
    st["id"] = sub_id
    st["k"] = sub_k

    status_res = hub_request("GET", f"/api/submit/status?id={urllib.parse.quote(sub_id)}&k={urllib.parse.quote(sub_k)}")
    sub = status_res.get("sub", {})
    verify = sub.get("verify") or st.get("verify", "")
    st["verify"] = verify
    save_state(st)

    if verify:
        ensure_verify_in_fmhub(verify)

    # If already confirmed and in a recheckable state, trigger an immediate recheck for the new release
    if sub.get("confirmed") and sub.get("status") in ("check red", "held", "asked", "waiting for Sven"):
        rc = hub_request("POST", "/api/submit/recheck", {"id": sub_id, "k": sub_k})
        if rc.get("ok") and rc.get("sub"):
            sub = rc["sub"]
            print("Triggered hub recheck for updated release!")

    print_status(sub, sub_id, sub_k)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
