# R72 · D-Ark Red and Blue

This test build targets a real game frame every 50 ms. Native mode is the
reference. The panel can skip an identical picture, and Smooth can show
intermediate poses. Neither counts as an extra frame from the ROM.

## Changes

* Run a second family of rotated sprite builders, tile emission, object lookup
  and bank transfers in native C++ when the code signature, inputs, memory
  range and instruction budget match. Keep the interpreter for other paths.
* Use the dormant colour emulator's internal memory for 20 KiB of guest RAM,
  a 32 KiB framebuffer, the audio transform and a 64-byte aligned 4 KiB card
  buffer. On tight heaps this still permits eight SD sectors per read.
  If the block is unavailable or insufficient the normal allocations and
  smaller DMA windows remain supported. Radio handoff never frees borrowed
  storage. The save format, audio volume and sample rate are unchanged.
* In real time, allow up to three ordinary CPU slices together when there
  is time before the next stream boundary. Limit the number of calls per
  batch. Keep the small slice during radio contact and interrupt handling.
* Recognize the 200-tick frame period on the verified D-Ark loop. Recover
  at most 16 ticks (4 ms) of previous lateness from the unused part of a
  later period. Keep at least one idle tick. Discard old debt after a stall
  of a full period, on pause, reset, restore or radio handoff. No global
  speed multiplier, skipped guest frames or changes to the ROM file.

## Measurements

The R71 reference on D-Ark Red, AMOLED 3× Native, measured 16.493 game FPS
across 2,950 intervals. Of 1,060 intervals above 55 ms, 759 had neither a
page read nor a motion interrupt. The longest was 311.110 ms. The card
staging buffer had fallen back to 0 KiB. This is a baseline from a device.
The R72 results below are host tests. They do not certify 20 FPS on ESP32-S3.

With fixed instruction budgets, 7,126 frames per edition matched the R71
state, video and PCM comparisons after initializing unused DAC storage in
both harnesses. The R72 differential test also checks 33,000 cases per
edition against the interpreter including rejected inputs. In a separate
five-run host timing comparison, median time spent in the worker fell by
5.6% for Red and 10.3% for Blue. The host cannot measure the benefit of
moving data from external to internal RAM on the boards.

The synthetic load test uses the live scheduler with a deterministic cost
of 1,700 ns per counted dispatch, a higher cost for the fallback interpreter,
and 4 µs per worker turn. Eight scripted scenes give 7,118 intervals per
edition after excluding the first frame of each scene. There is no model of
the SD, the panel, CPU cache or OS contention. Inputs are scripted by frame,
and changes to real-time pacing can lead to different paths.

| Edition | R71 simulated FPS | R72 simulated FPS | R71 above 55 ms | R72 above 55 ms |
| --- | ---: | ---: | ---: | ---: |
| Red | 18.977 | 19.702 | 1,227 | 620 |
| Blue | 18.124 | 19.457 | 2,427 | 442 |

With Python 3 and G++ on Linux, run the same script with each checkout and
each locally supplied cartridge. No cartridge or save is included.

```sh
python3 tests/digivice_r72_load.py ../R71 /path/to/own-d-ark.bin 1700
python3 tests/digivice_r72_load.py . /path/to/own-d-ark.bin 1700
```

## Check on a board

Start `DIGIVICE_USB.cmd` before opening the game. For a direct comparison
use D-Ark Red on AMOLED, Native 3×, Square, effects off, LCD Colours off,
saturation 100. Play the same route for about three minutes, then open the
quick menu to print the summary. Also try the LCD with the same inputs.

* Check `internal workspace 1` and `DMA staging 4 KiB` at startup or pause.
* Compare `ROM cadence`, intervals above 55 ms and the longest run. Check
  the 20-frame spans to find sustained slowdown even when the average looks good.
* `core work` separates active service time from normal idle waits.
  `recovered ticks` uses 250 µs units. Check page I/O, panel busy,
  PCM underruns and dropped samples alongside it.
