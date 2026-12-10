#!/usr/bin/env python3
"""Regenerate docs/images from the host test build.

Run ./run.sh first (it writes the screen captures and state JSON into build/).
Needs: pip install pillow numpy. The phone web page images also need Google Chrome
(or set CHROME=/path/to/chrome); without it they are skipped.
"""
import glob, json, os, re, shutil, subprocess, sys, tempfile, threading, http.server, socketserver
import numpy as np
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "../.."))
OUT = os.path.join(ROOT, "docs/images"); os.makedirs(OUT, exist_ok=True)
R = os.path.join(HERE, "build/round_relay/r_"); T = os.path.join(HERE, "build/tdisplay_relay/t_")

def load(p): return Image.open(p).convert("RGB")

def round_png(p, out):
    im = load(p); w, h = im.size
    m = Image.new("L", (w, h), 0); ImageDraw.Draw(m).ellipse((0, 0, w - 1, h - 1), fill=255)
    im = im.convert("RGBA"); im.putalpha(m); im.save(out)

def sheet(files, out, cols, gap=16, bg=(24, 26, 30, 255)):
    ims = [Image.open(f).convert("RGBA") for f in files]
    w, h = ims[0].size; rows = (len(ims) + cols - 1) // cols
    s = Image.new("RGBA", (cols * w + (cols + 1) * gap, rows * h + (rows + 1) * gap), bg)
    for i, im in enumerate(ims): s.alpha_composite(im, (gap + (i % cols) * (w + gap), gap + (i // cols) * (h + gap)))
    s.convert("RGB").save(out)

rmap = {"horizon": "horizon", "airspeed": "asp_mph", "altitude": "alt_m", "overspeed-alert": "asp_over", "status": "status",
        "settings": "cfg_over", "vario": "vario", "summary": "summary", "battery": "battery", "auto-range": "asp_auto",
        "min-height-alert": "min_height", "find-home": "find_home", "find-lost": "find_lost", "map-lost": "map_lost",
        "menu": "cfg_menu", "ask-streams": "cfg_streams", "update-mode": "update", "flight-log": "cfg_log", "wifi-password": "cfg_password", "gps-groundspeed": "gps_groundspeed", "gps-status": "gps_status", "gps-horizon": "gps_horizon"}
for k, v in rmap.items(): round_png(R + v + ".ppm", f"{OUT}/round-{k}.png")
# The touch menu exists only on the round board.
for k, v in {"touch-menu": "cfg_touch", "touch-alerts": "cfg_touch_alerts", "touch-info": "cfg_touch_info"}.items():
    round_png(R + v + ".ppm", f"{OUT}/round-{k}.png")
tmap = dict(rmap); tmap["wifi-info"] = "cfg_info0"
for k, v in tmap.items(): load(T + v + ".ppm").save(f"{OUT}/tdisplay-{k}.png")
sheet([f"{OUT}/round-{k}.png" for k in ("horizon", "airspeed", "altitude", "status")], f"{OUT}/round-overview.png", 4)
sheet([f"{OUT}/round-{k}.png" for k in ("gps-groundspeed", "gps-status", "gps-horizon")], f"{OUT}/round-gps-only.png", 3)
sheet([f"{OUT}/tdisplay-{k}.png" for k in ("horizon", "airspeed", "altitude", "status")], f"{OUT}/tdisplay-overview.png", 2)
sheet([f"{OUT}/tdisplay-{k}.png" for k in ("gps-groundspeed", "gps-status", "gps-horizon")], f"{OUT}/tdisplay-gps-only.png", 3)
for d, cols in (("round", 3), ("tdisplay", 3)):
    sheet([f"{OUT}/{d}-{k}.png" for k in ("vario", "summary", "battery")], f"{OUT}/{d}-extra-pages.png", cols)
for d, cols in (("round", 3), ("tdisplay", 3)):
    sheet([f"{OUT}/{d}-{k}.png" for k in ("find-home", "find-lost", "map-lost")], f"{OUT}/{d}-find.png", cols)
print("display images done")

# ---- phone web page: the real page, with the real device JSON, in headless Chrome ----
chrome = os.environ.get("CHROME") or shutil.which("google-chrome") or shutil.which("chromium") or shutil.which("chromium-browser")
if not chrome:
    print("no Chrome found: skipping web page images"); sys.exit(0)
page = re.search(r'R"rawliteral\((.*)\)rawliteral"', open(f"{ROOT}/src/web_page.h").read(), re.S).group(1)
def state(name, **kw):
    d = json.load(open(f"{HERE}/build/tdisplay_relay/{name}.json"))
    d.update(su=1, au=1, os=26.8, aa=300, ap="mavsphere-telemetry", bd=3, scr=3, led=3, ba=20, sr=0, ar=0, mn=0, bv=0, mh=0, pr=0,
             lq=0, ga=0, bz=1, vb=0, xp=1, af=1, r0=[80, 2, 10], r1=[80, 2, 10], r2=[1000, 50, 4], alert="", aMin=0, aGps=0, aSig=0, aOver=0,
             aAlt=0, aBatt=0, lk=0, hp=0, rq=0, fl=0); d.update(kw); return json.dumps(d)
states = {"web-flight": state("state_dev", asp=21.5, gs=24.2, alt=118, climb=1.8, masp=27.4, mgs=30.1, malt=142, roll=-14, pitch=4,
                             flt=312, trip=4180, far=640, mup=6.2, mdn=4.1, mah=940, minV=11.1, home=212, hbrg=143),
          "web-gps": state("state_gps", gs=21.3, alt=96, climb=0.9, mgs=26.0, malt=104, masp=None, flt=185, trip=2350, far=410, mup=4.0, mdn=3.2, home=180, hbrg=220)}
cur = {"s": ""}
class H(http.server.BaseHTTPRequestHandler):
    def do_GET(s):
        body, t = (page.encode(), "text/html") if s.path == "/" else (cur["s"].encode(), "application/json")
        s.send_response(200); s.send_header("Content-Type", t); s.end_headers(); s.wfile.write(body)
    def log_message(*a): pass
socketserver.TCPServer.allow_reuse_address = True
srv = socketserver.TCPServer(("127.0.0.1", 0), H); port = srv.server_address[1]
threading.Thread(target=srv.serve_forever, daemon=True).start()
for name, js in states.items():
    cur["s"] = js; tmp = tempfile.mktemp(suffix=".png")
    subprocess.run([chrome, "--headless=new", "--no-sandbox", "--disable-gpu", "--hide-scrollbars", "--window-size=390,3800",
                    "--force-device-scale-factor=2", "--virtual-time-budget=4000", f"--screenshot={tmp}", f"http://127.0.0.1:{port}/"],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
    im = load(tmp); a = np.array(im).astype(int); bg = a[-1, 0]
    last = np.where((np.abs(a - bg).sum(axis=2) > 40).any(axis=1))[0].max() + 16
    im = im.crop((0, 0, im.width, last)); im.save(f"{OUT}/{name}.png"); im.crop((0, 0, im.width, 2300)).save(f"{OUT}/{name}-top.png")
srv.shutdown(); print("web images done")
