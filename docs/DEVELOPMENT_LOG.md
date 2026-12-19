# CyberFish Development Log

This log records verified development progress. Entries about local previews or simulations do not mean those builds have been released in this repository.

## 2026-12-19 · Clear Water Creek

- **Windows preview:** Fixed a rendering issue that could deform tetra and guppy fins when Windows combined redraws. At both 240 and 480 display sizes, the fix eliminated all 42 mismatches seen in 45 matched-frame comparisons. Normal rendering and simulation state were unchanged.
- **Ecology simulation:** In 32 desktop simulations under standard lighting and gas exchange, 28 kept live individuals in all six groups throughout 120 model days. River snails temporarily had no live individuals in three runs before hatching resumed; in one run, both live snails and developing eggs were gone by model day 79.5. Stability over 120 days is not guaranteed.
- **ESP32-S3:** On-board benchmarking and acceptance for this revision are still pending. This update contains no firmware, binaries, or new assets.
