# CyberFish

An interactive virtual aquarium for Windows and ESP32-S3, with animated fish, dynamic aquatic habitats, and feeding simulation.

CyberFish shares simulation code between a Windows SDL2 simulator and a 240×240 RGB565 renderer for the Waveshare ESP32-S3-LCD-1.3-C. The Windows build includes the main aquarium and a separate ecosystem mode. The ecosystem tracks feeding, water conditions, plants, and aquatic animals.

## Build the Windows simulator

Use a C++20 compiler (e.g. MinGW-w64), CMake 3.25 or newer, Ninja, Git, and Python 3 for the Python-based checks. CMake fetches the pinned SDL2 release unless you point it to an existing copy.

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure

Run build/desktop_sim/CyberFish.exe or build/desktop_sim/CyberFishEcosystem.exe. The main simulator can also preview the embedded renderer with its --esp-live flag.

## ESP32-S3 and optional previews

The firmware source for the Waveshare board is under firmware/. With the pinned PlatformIO environment, the default board profile can be compiled using pio run -e waveshare_prism. This command only builds; it does not flash a board.

The optional six-scene Living Tank renderer and prism tour source are included for reference. Their experimental plates and sprite atlases, firmware binaries, and local validation logs are not included in this source release. Keep CYBERFISH_LIVING_VIEW at its default OFF unless you also supply the matching inputs. The freshwater ecology model and its headless tests do not require those optional inputs. The creek model now makes scuds forage only beside settled leaf litter; the tests verify consumption locality and nutrient conservation.

## Licensing

MIT covers the project code. The bundled runtime art and external dependencies retain their respective provenance and licenses; see [third-party notices](docs/LICENSES.md). Local save games, device backups, downloaded tooling, and unshipped evaluation assets are deliberately excluded.