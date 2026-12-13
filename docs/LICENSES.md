# Third-party software and media licenses

The MIT license applies to project code. Older entries also describe local evaluations; repository-relative artifact and art-source links in those entries are optional lab records and are not distributed here. The bundled moon-jellyfish sprite and derived embedded frames use tevy's Moon Jellyfish v1 LOD0 under CC0 1.0.

| Dependency/resource | Version | License/source | Use |
|---|---|---|---|
| SDL2 | 2.32.10 (planned/pinned) | zlib license; [upstream](https://github.com/libsdl-org/SDL) | Desktop window/input/2D renderer; acquired into local build tree |
| PlatformIO Core and Espressif32 platform | 6.1.18 / 6.4.0 | Apache-2.0. [Core](https://github.com/platformio/platformio-core) · [platform manifest](https://github.com/platformio/platform-espressif32/blob/v6.4.0/platform.json) | Project-local firmware build tools |
| Arduino-ESP32 | Espressif official 2.0.12 release ZIP | LGPL-2.1-or-later and component notices. [Upstream release](https://github.com/espressif/arduino-esp32/releases/tag/2.0.12) | Firmware framework, with the bundled ESP-IDF SDK |
| Xtensa ESP32-S3 GCC / RISC-V companion toolchain | 8.4.0+2021r2-patch5 | GCC GPL-3.0 with runtime exception, plus bundled component notices. [Espressif tools](https://github.com/espressif/crosstool-NG/releases/tag/esp-2021r2-patch5) | Host tools installed by PlatformIO. The application targets Xtensa. |
| esptool | 4.5.1 (PIO 1.40501.0) | GPL-2.0 or later. [Upstream](https://github.com/espressif/esptool/tree/v4.5.1) | Builds and inspects ESP images |
| Arduino_GFX | 1.4.9 | BSD-2-Clause and component notices. [Upstream license](https://github.com/moononournation/Arduino_GFX/blob/master/license.txt) | ST7789 display transport and initialization |
| Project-owned C++ test harness | n/a | Project code | Tests; no third-party dependency |
| Waveshare board documentation/examples | Current docs; consulted only | Waveshare; [docs](https://docs.waveshare.net/ESP32-S3-LCD-1.3/) | Hardware facts and future adapter reference; no vendor source copied into simulator |
| HoloCubic / HoloCubic AIO | Not used | GPL-3.0 per project specification | Reference only; no code copied |
| LiquidDuck ESP32 | Not used | PolyForm Noncommercial 1.0.0 per upstream README/specification | Algorithm/licensing reference only; no code copied |
| Aquascape, tetra, clownfish, guppy, ribbon plant, Java fern, and Anubias PNGs | 2026-11-29 | Original AI-generated artwork from OpenAI ImageGen for CyberFish. Fish and plants were cropped into PNG sprites. | Windows scene textures and source for reduced ESP art. No stock-photo or game assets were used. |
| Windows Imaging Component and GDI | Windows system APIs | Provided with Windows | PNG decoding and local system font rasterization. Font files are not bundled. |
| Standalone ESP-IDF LCD adapter | Plan01 reference source | [ESP-IDF upstream v5.4.2](https://github.com/espressif/esp-idf/tree/v5.4.2) | Archived as reference; the active target links the SDK bundled by Arduino-ESP32. |
| Waveshare ESP32-S3-LCD-1.3 official Arduino demo archive | Retrieved 2026-11-29; SHA-256 `caf4ed698afdcf7d4658913258344b398da3c24e3d752733b626ac627766f168` | [official demo download](https://files.waveshare.com/wiki/ESP32-S3-LCD-1.3/ESP32-S3-LCD-1.3-Demo.zip) | Read to verify the Prism display example and board settings. No vendor code or assets were copied into CyberFish. |

For any later fonts, sprites, models, audio, or generated media, record creator/source, version, license, modifications, and redistribution rights before shipping.

## Plan04 offline assets and preview tooling · 2026-12-01

| Author and source | Pin and license | Use and attribution |
|---|---|---|
| Dimitrios Savva (photography), Rico Cilliers (processing), [Poly Haven Rock Boulder Dry](https://polyhaven.com/a/rock_boulder_dry) | Three 1K JPEG originals, [CC0 1.0](https://polyhaven.com/license) | Offline rock surface sample. Attribution optional. Filenames and hashes in inventory. |
| Kenney, [Fish Pack](https://kenney.nl/assets/fish-pack) | 2.0, archive and embedded License.txt, CC0 1.0 | Previewed two transparent sprites. Optional credit “Kenney (www.kenney.nl)”. |
| Quaternius, [Animated Fish Pack](https://quaternius.com/packs/animatedfish.html) | 2018 release, CC0 1.0, license included. [Author's alternate distribution](https://opengameart.org/content/animated-fish) | Primary Drive download returned quota exceeded. Downloaded the same named pack from the author's own posting and verified the included license and seven model names against the official listing. Three meshes projected for review. Credit optional. |
| Roth 1312, [Blue dream Neocaridina davidi](https://commons.wikimedia.org/wiki/File:Blue_dream_Neocaridina_davidi.jpg) | 2025-06-09 upload; [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | Required credit for the sheet: “Blue dream Neocaridina davidi”, Roth 1312, Wikimedia Commons, CC BY 4.0. Scaled, composited and quantized in the small preview. Retain this attribution, source and license link with redistributed derivatives. |
| [ambientCG](https://docs.ambientcg.com/license/) | CC0 1.0 | Evaluated as an alternative material source; no file acquired. |
| [Pillow](https://pillow.readthedocs.io/en/stable/about.html#license), [NumPy](https://numpy.org/doc/stable/license.html) | 13.0.0 (MIT-CMU), 2.3.5 (BSD-3-Clause and bundled notices) | Existing host runtime, offline selection-sheet generation only. CPython 3.12.14; Windows supplies Microsoft YaHei for labels. |

[SHA-256 pins, sizes and original archive-member metadata](../artifacts/plan04_20261201/asset-inventory.json). The unaltered source archives, three material maps and reference photo live under art_source/plan04. No added asset ships with either application.

## Plan08 marine preview generation · 2026-12-02

| Author/source | License or pin | Use |
|---|---|---|
| CyberFish project-authored `render_marine_candidates.cs` | Project code | Draws isolated ecology/layout concepts; no external models or textures are embedded. |
| Existing clownfish ImageGen sprite | Recorded in this file's existing AI-art row | Reused only as a reef-candidate visual; official freshwater configuration is unchanged. |
| Windows `System.Drawing` / GDI+ | Inbox Windows APIs | Offline PNG and GIF generation and decode verification; no package installation. |
| NOAA, WoRMS, Western Australian Museum and cited peer-reviewed source pages | Research references only; no source media copied | Species identity, habitat and behavior checks linked in `artifacts/plan08_20261203/MARINE_SPECIES_CANDIDATES.md`. |

Candidate concepts are intentionally disclosed as illustrations rather than production-quality or taxonomically exact models. They remain outside both applications until user selection.

## Plan05 offline production tool

Blender 4.5.17 LTS, offline editing and rendering tool, GPL-3.0-or-later for current Blender source with bundled component notices. The official Windows x64 portable archive is pinned by the SHA-256 in the [installation record](../artifacts/plan05_20261201/blender_install_report.md). The procedural meshes and preview renders use project-authored geometry and the three Plan04 CC0 Rock Boulder Dry texture files by Dimitrios Savva and Rico Cilliers. [Blender license](https://www.blender.org/about/license/).

SensorLib 0.5.2 is pinned to `lewisxhe/SensorLib@0.5.2` in the separate QMI8658 compile target. Lewis He, MIT with bundled component notices. The QMI8658 path uses Arduino Wire/SPI from the installed core. [Pinned license](https://github.com/lewisxhe/SensorLib/blob/v0.5.2/LICENSE).

## Plan07 animal candidates

| Source | Pin and license | Use |
|---|---|---|
| tevy Moon Jellyfish | v1, LOD0/1/2, CC0 1.0 | Original GLBs, decoded editable previews and sprite tests |
| Pixor / Frakassets Jellyfish | 2026-12-02 snapshot, CC0 | Unmodified GLB and 48px atlas, plus derived comparison renders |
| Roth 1312, Blue dream Neocaridina davidi | Plan04 original, CC BY 4.0 | Scaled for visual comparison. No texture projection or baking |
| Three.js distribution, Meshoptimizer and Basis Universal | three@0.186.1, MIT for Three.js and Meshoptimizer 1.1, Apache-2.0 for Basis Universal | One-time project-local offline format conversion with Node 24.21.0 |

[License audit, source links and attribution](../artifacts/plan07_20261202/LICENSE_AUDIT.md) · [Pinned file hashes](../artifacts/plan07_20261202/asset_manifest.json)

The integrated marine atlas and RGB565 frames use tevy Moon Jellyfish v1 LOD0, CC0 1.0, converted and baked from the audited Plan07 source. The Blue Dream and river snail geometry, motion, and ocean background were authored for CyberFish. Roth 1312's CC BY 4.0 photograph remains a design reference credited in Plan07. [Source model](https://tevy.dev/models/jellyfish) · [Baked asset hashes](../artifacts/habitat_integration/art_metrics.json)

`Microsoft YaHei UI`: Windows system font used through GDI for local Simplified Chinese UI rasterization. Not bundled or redistributed; governed by the Windows license.

## 2026-12-13 prism tour

The separate board preview reuses the project's aquascape, ribbon, fern,
broadleaf and ocean assets and the three habitat plates and seven side atlases
from `artifacts/pc-feeding-20261204-9d03ef14`. The seven project-authored
models are documented in the [Plan15 audit](../artifacts/plan15-p2-20261203-09e7542/PLAN15_ASSET_LICENSE_AUDIT.md).
The embedded moon animation retains the tevy attribution above. The offline
packer uses the Windows GDI+ system API. No new external library is distributed.
