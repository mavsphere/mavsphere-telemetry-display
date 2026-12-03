# Installing without PlatformIO, and making releases

## Installing a release

- **In the browser:** open the project's flasher page (GitHub Pages, once a release has been published), plug in the board, pick your build and press install. It needs Web Serial (Chrome or Edge on a computer). Leave "erase device" unticked to keep saved settings.
- **By hand:** download `mavsphere-<build>-<version>.bin` from the release and write it at address `0x0`, for example `esptool.py --chip esp32c3 write_flash 0x0 mavsphere-instrument-1.4.bin` (`--chip esp32` for T-Display and gateway). This clears saved settings.

- **Over Wi-Fi**, once a unit already runs version 1.4 or later: use `mavsphere-<build>-<version>-update.bin`. Settings are kept. See [updating.md](updating.md).

Build names are the PlatformIO environments listed in the [README](../README.md).
Flashing the wrong board's build will not work.

## What CI does

`.github/workflows/firmware.yml` builds all nine environments on every push and
pull request, and checks that each screen build's application would be accepted
by update over Wi-Fi. Each run keeps the packaged files as downloadable artifacts
(`release-files` and `web-flasher`), so a branch can be flashed without building
it locally.

## Publishing a release

One-off setup, in the repository's settings on GitHub:

1. **Pages** > Source: **GitHub Actions**.
2. **Environments** > `github-pages` > Deployment branches and tags: add a tag rule `v*`. Without it GitHub refuses to deploy from a tag. (The environment appears after Pages is switched on.)

For each release:

1. Set `FW_VERSION` in `src/main.cpp` and merge to `main`.
2. Tag it to match and push the tag:

   ```sh
   git tag v1.4
   git push origin v1.4
   ```

The workflow checks the tag against `FW_VERSION`, builds, publishes a GitHub
release with the images for each build and their checksums, and deploys the flasher
page. If only the flasher step fails, the release is still there.

The MAVLink library is fetched at its latest commit at build time, so two builds
of the same tag on different days can differ.
