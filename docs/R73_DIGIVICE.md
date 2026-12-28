# R73 D-Ark menu performance

R73 targets the in-game selector used to navigate between CARD, DIGIMON,
MAP and other destinations on D-Ark Red and Blue. It builds for both the
AMOLED 2.16″ and LCD 1.54″. Apply the incremental files to a complete R72
checkout. Existing save files retain their format.

## Where the work goes

At 20 game frames per second, consecutive guest frames should be about
50 ms apart. The R72 display transfer and guest CPU can already overlap.
A long guest CPU turn can delay a frame even with an idle panel and no card
access. Count completed ROM frames separately from interpolated panel posts.

* Resolve verified CPU operations into a lookup table when opening a
  cartridge. Check the complete instruction address and keep the original
  worker slice boundaries.
* Evaluate additional D-Ark display descriptors, position and velocity,
  keyframe operands, channel setup and countdowns directly. Check the
  program spans, memory ranges and instruction budgets. Leave unsupported
  cases to the interpreter. A menu button never selects a shortcut.
* Reuse phase factors across the five FFT streams during audio decoding.
  Retain the order of each butterfly and final accumulation, PCM gain,
  noise history, overlap and sample rate.
* Preserve the R72 pacing rules, input queue, motion and radio handling.
  The counters below do not write to the SD card during play.

## Measuring on a board

Connect USB and run the updated `tests\DIGIVICE_USB.cmd`. Use Native mode
and the same zoom and save for both runs. Enter the in-game selector and
pause in the TamaNest menu to separate loading from steady play. Resume,
navigate the selector for 30 seconds and pause again. Repeat while leaving
the selection still. Record a separate session for walking and battles.

The R73 `selector` line counts consecutive frames using the verified menu
background. It excludes transitions into and out of that background and
resets at each pause. It identifies a visual layout, not the selected text.
Calculate FPS as 1,000,000 divided by the average interval in microseconds.
The peak and counts above 50 ms and 55 ms reveal stalls that the average
can hide. The final two fields measure worker service time and how often
it exceeds 50 ms. Worker time includes synchronous reads and may include
preemption. It excludes dedicated panel transfers and time spent asleep.

## Regression tests

Use a locally owned D-Ark program. The tests do not require an existing
save. Run from the R73 project root on Linux.

```sh
g++ -std=c++20 -O2 -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r73.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr73
/tmp/dvr73 "$ROM"
python3 -B tests/digivice_r72_load.py ../R72 "$ROM" 1700 --selector
python3 -B tests/digivice_r72_load.py . "$ROM" 1700 --selector
```

The differential test exercises 27 entries with 6,000 cases each per
edition. Across Red and Blue, 295,004 cases matched the reference CPU and
28,996 fell back without changing state. Fixed-budget and live-worker
replays matched R72 over 7,126 frames per edition in each mode. Save
round trips were checked on both D-Ark editions, three D-3 editions and
Digivice 25th.

The optional selector test enters the menu and then repeats a navigation
input every nine frames in a separate run. Under the existing R72 synthetic
cost model, the Red navigation run had 91 of 700 intervals over 55 ms
in R72 and 77 in R73. This model charges a fixed cost per interpreter
dispatch. It cannot predict ESP32-S3 cache stalls, real panel and card
latencies or operating system scheduling. Neither a 50% speedup nor a
sustained 20 FPS on hardware has been established.
