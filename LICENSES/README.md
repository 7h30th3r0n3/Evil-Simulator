# Third-party licenses

| Component | License |
| --- | --- |
| `firmware/` (Evil-M5Project, submodule) | MIT, notes on its Sub-GHz parts in its `LICENSES.md`. `rf_gate.h` (AGPL-3.0) is not built into the simulator |
| `vendor/arduino` (Arduino core for ESP32) | LGPL-2.1-or-later, see [LGPL-2.1.txt](LGPL-2.1.txt); some files Apache-2.0, see their headers |
| `vendor/idf` (ESP-IDF headers) | Apache-2.0, see [Apache-2.0.txt](Apache-2.0.txt) |
| `vendor/M5GFX` | MIT, see [M5GFX.txt](M5GFX.txt); bundled fonts and LovyanGFX parts keep the notices in their files |
| `vendor/mbedtls` | Apache-2.0 or GPL-2.0-or-later, see [mbedtls.txt](mbedtls.txt) |
| `vendor/TinyGPSPlus` | LGPL-2.1-or-later, see [LGPL-2.1.txt](LGPL-2.1.txt) |
| `web/img/cardputer.webp` | product photo, property of its owner, not covered by the MIT license |

The sources and the build files are all in this repository, so the simulator can be rebuilt with a modified version of any LGPL library.
