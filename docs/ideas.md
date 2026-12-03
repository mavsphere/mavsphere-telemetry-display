# Ideas and roadmap

Nothing here is promised. It is where the project could go.

**Near term**
- Make the dial ranges (max speed, max altitude) menu items instead of build-time constants.
- A larger flash partition (`huge_app.csv`): the T-Display relay build uses about 90% of the default app partition.
- Alert for link quality (radio RSSI) and GPS fix loss.
- A host-side test harness in the repo (currently the author's local).

**Hardware**
- T-Display S3 and other ESP32-S3 round/rectangular screens.
- A buzzer or vibration motor for alerts, so you don't have to look at the screen.
- Battery-powered case with a charger board for a wearable unit.

**Telemetry**
- Uplink: send commands from the web page or a laptop back to the aircraft through the radio.
- Other protocols (CRSF/ELRS, FrSky S.Port, LTM/MSP for Betaflight and iNav).
- Other radios, including SiK-style and ExpressLRS MAVLink.
- Flight log: record the stream on an SD card or in flash for replay.

**Display**
- A map page with the aircraft and home (needs the screen real estate, or the phone page).
- User-chosen page order and which instruments to show.
- Night mode and colour themes.

**MavSphere**
- Show the state of a MavSphere-connected vehicle, not just a local radio, and use the unit as a hardware instrument cluster for a shared remote-controlled vehicle.
