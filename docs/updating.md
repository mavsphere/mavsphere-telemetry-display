# Updating over Wi-Fi

Every screen build can take new firmware from a browser, with no cable. The unit
serves the upload page itself: there is no website or app, and it never fetches
anything from the internet. The `gateway` build has no screen or buttons and is
updated by USB only.

**The first install of a version with this feature must be by USB** ([README](../README.md), [releases.md](releases.md)).

## Steps

1. Get the update file for this unit's build:
   - your own build: `pio run -e tdisplay_relay`, then `.pio/build/tdisplay_relay/firmware.bin`;
   - or from a release: `mavsphere-<build>-<version>-update.bin` (not the file without `-update`).
2. On the unit, disarmed: settings menu > **System** > **Firmware update**, and press again to confirm. It restarts into update mode.
3. On a laptop or phone, join the Wi-Fi network `mavsphere-update` with the password on the unit's screen.
4. Browse to `http://192.168.4.1/update` (or `http://mavsphere.local/update`). Many devices offer the page by themselves on joining.
5. Choose the file and press **Upload and install**. The unit writes it, checks it and restarts.

| On the unit | Upload page |
|:--:|:--:|
| ![](images/tdisplay-update-mode.png) | <img src="images/web-update.png" width="260"> |

From WSL, the browser's file chooser can open the file under `\\wsl$\<distro>\home\...`.

## What update mode does

- The instruments, radio, alerts and relay are all stopped.
- The access point has a new random password each time.
- A short or long button press cancels, and so do ten minutes without activity. Either way the unit restarts as before. It is only ever in update mode for one start, so switching it off and on also leaves it.
- It cannot be started while the telemetry says the aircraft is armed. A source that doesn't report arming can't be checked, so don't start one in flight.

## What is refused

The running firmware is left alone if the file:

- is not an application image (for instance a release's full USB image);
- is for the other chip or the other board;
- is for a different role of the same board (say `tdisplay_wifi` onto a `tdisplay_relay`), unless **Change build** is ticked;
- has no MavSphere build marker (other firmware, or a version older than this feature);
- is incomplete or fails the ESP32's own image check.

The new firmware goes into the spare one of two slots, and the unit only switches
to it once it has passed these checks, so an interrupted upload changes nothing.
It does **not** roll back by itself if a new version installs correctly and then
crashes: reflash that unit by USB.

Settings and the last seen aircraft position are kept.

## Security

The upload travels over the update access point's own WPA2 network. Anyone who
can read the unit's screen can update it, which is the same person who could
plug a cable in. Update files are not signed.
