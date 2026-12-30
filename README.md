# Evil-M5Project simulator

### [Open the simulator](https://7h30th3r0n3.github.io/Evil-Simulator/)

The real [Evil-M5Project](https://github.com/7h30th3r0n3/Evil-M5Project) V2 firmware, compiled to WebAssembly and running in a web page on a simulated Cardputer. Same menus, same screens, same keys, same `I` help: the firmware sources are used as they are apart from one group of Sub-GHz decoders (see Limits), only the hardware underneath is replaced.

To put it on a device, use the [Evil-Flasher](https://7h30th3r0n3.github.io/Evil-Flasher/). Each feature is documented in the [wiki](https://github.com/7h30th3r0n3/Evil-M5Project/wiki).

Nothing is transmitted. The WiFi networks, Bluetooth devices, LAN hosts, tags, remotes and people around the device are invented and live inside the page.

## Run it

```sh
git clone --recursive https://github.com/7h30th3r0n3/Evil-Simulator.git
source ~/emsdk/emsdk_env.sh     # Emscripten
make serve                      # builds, then http://localhost:8791
make deploy                     # publishes web/ to GitHub Pages
```

`?run=Wall Of Flipper` opens a feature directly, handy for links from the wiki.

## How it is put together

| Path | Role |
| --- | --- |
| `firmware/` | Evil-M5Project, as a submodule, never modified |
| `tools/patch-firmware.sh` | copies it to `build/fw` and applies the edits a browser needs |
| `tools/key-hints.py`, `src/keys.cpp` | note which keys the current screen tests for, so the page can light them up |
| `shim/` | headers that stand in for ESP-IDF, the Arduino core, BLE, M5Unified, RadioLib |
| `src/rt.cpp` | FreeRTOS on fibers, with a virtual clock |
| `src/gfx.cpp` | screen, keyboard, speaker |
| `src/net.cpp`, `src/ble.cpp`, `src/chips.cpp`, `src/misc.cpp` | WiFi and sockets, Bluetooth, the HAT radio chips, serial, SD and USB |
| `src/world*.cpp` | the invented neighbourhood |
| `vendor/` | M5GFX, Arduino libraries, mbedTLS, TinyGPSPlus: only the files the build uses |
| `src/victims.cpp`, `src/peers.cpp` | phones and PCs that fall for the attacks, the ESP32-C5, mesh friends, GPS |
| `sd-extra/` | sample captures and settings added to the simulated SD card |
| `web/` | the page |
| `tests/sweep.cjs` | opens every menu entry in a fresh boot and reports crashes |
| `tests/keys.cjs` | lists the keys lit on the first screen of every entry |

## Limits

- Any WiFi password of 8 characters or more is accepted. `Evil-Lab` / `password123` is joined at boot.
- The NFC relay needs a second device, so it only shows its waiting screens.
- LLM Chat answers with a canned text.
- Timing, memory use and radio range are not those of a real Cardputer: test firmware changes on hardware.
- The rolling-code gate decoders (Somfy, Nice Flor-S, Security+, Hormann HSM, Marantec, Dooya, CAME Atomo and Twee) are left out, because their code is under AGPL-3.0. In the simulator, Cap Sub-GHz does not recognise those remotes.

## License

MIT, see [LICENSE](LICENSE). The libraries in `vendor/` keep their own licenses, listed in [LICENSES](LICENSES/README.md). The Cardputer photo (`web/img/cardputer.webp`) is a product photo that belongs to its owner and is not covered by the MIT license.

For education and authorized testing only.
