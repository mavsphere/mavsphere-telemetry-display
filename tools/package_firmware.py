#!/usr/bin/env python3
"""Packages built firmware for releases and the browser flasher (used by CI).

  python3 tools/package_firmware.py collect ENV DIST     after `pio run -e ENV`
  python3 tools/package_firmware.py site DIST OUT VER    flasher page + release files

`collect` copies the images PlatformIO would flash into DIST/ENV/. `site` turns
every collected build into an ESP Web Tools manifest and a single "factory"
image (flash at 0x0), and writes the flasher page.
"""
import hashlib, html, json, os, shutil, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# environment -> (chip as ESP Web Tools names it, description)
BUILDS = {
    "instrument":        ("ESP32-C3", "Round display: wired to the radio"),
    "instrument_relay":  ("ESP32-C3", "Round display: radio + Wi-Fi relay and web page"),
    "instrument_wifi":   ("ESP32-C3", "Round display: Wi-Fi receiver"),
    "instrument_espnow": ("ESP32-C3", "Round display: ESP-NOW receiver"),
    "tdisplay":          ("ESP32", "LilyGo T-Display: wired to the radio"),
    "tdisplay_relay":    ("ESP32", "LilyGo T-Display: radio + Wi-Fi relay and web page"),
    "tdisplay_wifi":     ("ESP32", "LilyGo T-Display: Wi-Fi receiver"),
    "tdisplay_espnow":   ("ESP32", "LilyGo T-Display: ESP-NOW receiver"),
    "s032":              ("ESP32", "ESP32-2432S032 3.2-inch: wired to the radio"),
    "s032_relay":        ("ESP32", "ESP32-2432S032 3.2-inch: radio + Wi-Fi relay and web page"),
    "s032_wifi":         ("ESP32", "ESP32-2432S032 3.2-inch: Wi-Fi receiver"),
    "s032_espnow":       ("ESP32", "ESP32-2432S032 3.2-inch: ESP-NOW receiver"),
    "gateway":           ("ESP32", "Plain ESP32 (no screen): Wi-Fi relay"),
}

PAGE = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>MavSphere Telemetry Display: install</title>
<style>body{{font:16px system-ui,sans-serif;max-width:40em;margin:2em auto;padding:0 1em}}select{{font:inherit;width:100%;padding:.4em;margin:.5em 0 1em}}</style>
<script type="module" src="https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module"></script>
</head><body>
<h1>MavSphere Telemetry Display</h1>
<p>Version {version}. Plug the board into this computer by USB, choose your build and press install.
Needs a browser with Web Serial, such as Chrome or Edge on a computer.</p>
<label>Build<select id="build">{options}</select></label>
<esp-web-install-button id="install" manifest="{first}.json"></esp-web-install-button>
<p><b>Choose the right board.</b> The installer refuses the wrong chip, but it can't tell a T-Display from a plain ESP32.</p>
<p>Leave "erase device" unticked to keep your saved settings.</p>
<p><a href="https://github.com/mavsphere/mavsphere-telemetry-display">Source and documentation</a></p>
<script>document.getElementById('build').onchange=e=>document.getElementById('install').setAttribute('manifest',e.target.value+'.json');</script>
</body></html>
"""


def check_update_image(env, path):
    """The same tests the unit makes before installing a file over Wi-Fi."""
    with open(path, "rb") as f:
        data = f.read()
    chip = {"ESP32": 0, "ESP32-C3": 5}[BUILDS[env][0]]
    problems = []
    if data[:1] != b"\xe9" or data[32:36] != (0xABCD5432).to_bytes(4, "little"):
        problems.append("not an application image")
    if int.from_bytes(data[12:14], "little") != chip:
        problems.append("unexpected chip id")
    if f"MVSFW1:{env};".encode() not in data:
        problems.append("build marker missing")
    if problems:
        sys.exit(f"{env}: " + ", ".join(problems))
    print(f"{env}: {len(data)} byte application, accepted for update over Wi-Fi")


def collect(env, dist):
    out = subprocess.check_output(["pio", "project", "metadata", "-d", ROOT, "-e", env, "--json-output"])
    extra = json.loads(out)[env]["extra"]
    images = [(int(str(i["offset"]), 0), i["path"]) for i in extra.get("flash_images", [])]
    images.append((int(str(extra.get("application_offset") or "0x10000"), 0),
                   os.path.join(ROOT, ".pio", "build", env, "firmware.bin")))
    if len(images) < 3:
        sys.exit(f"{env}: expected bootloader, partition table and application, got {images}")
    if env != "gateway":  # it has no update mode
        check_update_image(env, images[-1][1])
    target = os.path.join(dist, env)
    os.makedirs(target, exist_ok=True)
    parts = []
    for offset, path in sorted(images):
        name = os.path.basename(path)
        shutil.copy(path, os.path.join(target, name))
        parts.append({"path": name, "offset": offset})
    with open(os.path.join(target, "parts.json"), "w") as f:
        json.dump(parts, f, indent=2)
    print(env, " ".join(f"{p['path']}@{p['offset']:#x}" for p in parts))


def merge(folder, parts):
    """One image to write at 0x0; the gaps (including saved settings) are blank."""
    image = bytearray()
    for p in sorted(parts, key=lambda p: p["offset"]):
        with open(os.path.join(folder, p["path"]), "rb") as f:
            data = f.read()
        if p["offset"] < len(image):
            sys.exit(f"{folder}: {p['path']} overlaps the image before it")
        image += b"\xff" * (p["offset"] - len(image)) + data
    return bytes(image)


def site(dist, out, version):
    found = [e for e in BUILDS if os.path.exists(os.path.join(dist, e, "parts.json"))]
    missing = [e for e in BUILDS if e not in found]
    if missing:
        sys.exit("no build for: " + ", ".join(missing))
    web, release = os.path.join(out, "web"), os.path.join(out, "release")
    os.makedirs(web, exist_ok=True)
    os.makedirs(release, exist_ok=True)
    sums = []
    for env in found:
        chip, text = BUILDS[env]
        folder = os.path.join(dist, env)
        with open(os.path.join(folder, "parts.json")) as f:
            parts = json.load(f)
        shutil.copytree(folder, os.path.join(web, env), dirs_exist_ok=True)
        manifest = {"name": "MavSphere " + text, "version": version, "new_install_prompt_erase": True,
                    "builds": [{"chipFamily": chip,
                                "parts": [{"path": f"{env}/{p['path']}", "offset": p["offset"]} for p in parts]}]}
        with open(os.path.join(web, env + ".json"), "w") as f:
            json.dump(manifest, f, indent=2)
        data = merge(folder, parts)
        name = f"mavsphere-{env}-{version}.bin"
        with open(os.path.join(release, name), "wb") as f:
            f.write(data)
        sums.append(f"{hashlib.sha256(data).hexdigest()}  {name}")
        if env != "gateway":  # the application alone, for update over Wi-Fi
            with open(os.path.join(folder, "firmware.bin"), "rb") as f:
                app = f.read()
            name = f"mavsphere-{env}-{version}-update.bin"
            with open(os.path.join(release, name), "wb") as f:
                f.write(app)
            sums.append(f"{hashlib.sha256(app).hexdigest()}  {name}")
    options = "".join(f'<option value="{e}">{html.escape(BUILDS[e][1])}</option>' for e in found)
    with open(os.path.join(web, "index.html"), "w") as f:
        f.write(PAGE.format(version=html.escape(version), options=options, first=found[0]))
    with open(os.path.join(release, "SHA256SUMS"), "w") as f:
        f.write("\n".join(sums) + "\n")
    print(f"{len(found)} builds packaged")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "collect":
        collect(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 5 and sys.argv[1] == "site":
        site(sys.argv[2], sys.argv[3], sys.argv[4])
    else:
        sys.exit(__doc__)
