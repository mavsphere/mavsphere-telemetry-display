# Contributing

Thanks for helping. Issues and pull requests are welcome.

- **Bugs:** say which board and `pio` environment, your radio, and what you saw on screen and in the serial monitor (115200).
- **Hardware reports:** a "works on my board" note is useful too, especially for boards and radios not listed in the README.
- **Pull requests:** keep them focused. Build the environments your change touches (`pio run -e instrument -e tdisplay_relay` covers both chips), and keep the code compiling under the default GCC 8 / `-std=gnu++11`.
- **Tests:** run `test/host/run.sh` (about a minute the first time); add a check there for new logic.
- **Style:** match the surrounding code. Short comments that say why, not what.
- Don't commit credentials or personal Wi-Fi details.

By contributing you agree that your contribution is licensed under the MIT licence of this project.
