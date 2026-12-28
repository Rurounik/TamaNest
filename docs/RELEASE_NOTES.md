# Rurounik R61 · Nest ON

This is a modified build of TamaNest 1.16.2 by WavieGotchi. [Complete source](../) · [Controls and installation](../README.md) · [R41 base](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r41)

## R61 · Nest ON performance test

This branch keeps the R60 CPU and the existing v1 save format. Use a copy of
your microSD saves and Bank. Flash the full image for your board at 0x0.
A full flash resets device preferences and OTA slots.

- The CPU checks live input registers and flags, memory dependencies and
  device deadlines before reusing Thumb execution. Repeated waits in SRAM
  also validate the instructions in RAM. Changes to the cartridge discard
  cached spans. A held key never selects a faster CPU clock.
- The core batches inactive timer checks, equal-byte comparisons, arithmetic
  and packed pixel searches when the instruction sequence matches. The
  interpreter still handles pending interrupts, mismatches and exits.
- The recognized SRAM driver programs consecutive halfwords into the
  writable NOR overlay. The guest executes the first and last writes and
  its read-back check. For repeated aligned 256-byte pages, the core can
  replay the two edge transactions through the serial controller at the
  original cycle cost after checking driver code, registers and stack.
  Native transfer timing is a model of 16 CPU cycles
  per intervening word. This changes the duration of save operations,
  including the long one during hatching. Original ROM files stay read-only.
- A complete 128 × 128 window can be presented on the next LCD scan.
  Smaller updates can still accumulate. The 32 ms sound queue plays at
  normal speed with sufficient data. If it runs low during an active group,
  one 8 ms output block can cover 6–8 ms of guest time at the same pitch.
  An extended producer stall can still cause a gap.
- Reference for idle detection, NOR programming and LCD transfer behavior:
  [nijiiro-egg architecture](https://github.com/oreo-fox/nijiiro-egg/blob/41204c92e98a8882d5c90a9876d8990f3b63e285/docs/ARCHITECTURE.md).
  The implementation here uses the Nest ON C code, memory layout and
  scheduler. No desktop runtime is needed.

For a hardware test, use X1. Check hatching, room to yard to clock,
rapid icon selection and the bath sound. The USB line starts with
`NEST ON R61` and reports guest speed, audio gaps and backlog. The
changed-frame count varies by scene.

Run `bash tests/nest_on/check.sh` for the basic checks and an audio queue
simulation. With private ROM paths it also compares against the stepping
CPU using the same display and storage models. Use
`bash tests/nest_on/flash.sh ROM SAVE MILLISECONDS KEYS` with a local
pre-write save for a separate comparison. This test charges the batched
transfers the original serial instruction cost and compares the complete
save with the original driver running instruction by instruction. The
normal build uses native transfer timing.

## R60 · Nest ON test

Use the source in an empty folder. Run `FAST_UPDATE.cmd` for AMOLED 2.16 or
`FAST_UPDATE_LCD.cmd` for LCD 1.54. The complete ESPConnect images for the
two boards start at 0x0. The partition layout matches R58 and R59. Keep
a separate copy of your microSD saves before trying this experimental core.

### Execution and timing

- Nest ON fetches ARM and Thumb instructions from the cartridge and SRAM.
  Its processor, timers, RTC, LCD and serial logic live in `components/nest_on`.
  The M!X key queue and audio producer run on the host. The firmware selects
  its PLL and decides how to respond to a press. The optional whole-game
  speed setting defaults to X1. FAST MENUS is absent from the Nest ON menu.
- Short button edges are latched for a minimum of 44 ms down and 54 ms up
  in Nest ON. In host tests, Wonder Garden and Fantasy Meets accepted a
  40 ms press and required a 50 ms release between consecutive A presses.
  The latch preserves held buttons and never generates repeats. M!X keeps
  its own 32 ms and 16 ms intervals.
- A data cache can replay an executed Thumb span when registers and all read
  dependencies agree. Cartridge writes invalidate the cache. Repeated polling
  is bounded by the next event. A forward copy runs in batches only when all
  four ARM instructions and the memory limits agree. Each batch charges the
  CPU for every completed iteration. The interpreted path handles other code.
- The graphics path checks the routines in the guest's RAM before composing
  indexed layers. It models a transfer cost per row and lets the original
  firmware finish its last pixel. The host waits for the return before
  showing the completed RGB window. Intermediate indexed windows stay private.
  Transfer timing is a model and still requires validation on the ESP32-S3.
- The v1 save stores an optional cursor for a suspended draw. Older saves with
  no cursor still load. Keep the pre-test save for returning to an older build.
  The host still provides the existing DLC, EZTOOLS, BLE, ESP-NOW and
  cross-edition gift bridge. No cartridge or player save is distributed.

### Verification

Run `bash tests/nest_on/check.sh` from the source root. Supplying a list of
local 8 MiB ROM paths adds idle and input runs, a comparison against the
instruction-at-a-time CPU, and mid-draw restarts. The CPU comparison keeps
the same graphics model. The separate pixel test in `tests/nest_on/graphics.sh`
compares the renderer with the cartridge routine for sampled windows.

On hardware, start with Wonder Garden and Fantasy Meets at X1. Check the room,
the yard and the clock with B, then open and close menus with A/B/C. Test a
normal idle animation, screen wake, Save & Quit and reopen. The USB line
`NEST ON R60` includes guest speed, changed frames, faults, audio gaps and
backlog. A stationary scene may produce very few changed frames. Verify
the two radio paths with a peer and phone before using valuable saves.

## R59 · Meets and ON rendering

Extract the incremental ZIP over R58 or unpack the full source ZIP into an
empty directory. Use `FAST_UPDATE.cmd` for AMOLED 2.16 or `FAST_UPDATE_LCD.cmd`
for LCD 1.54. R59 retains the R58 save format and partitions.

The ARM core checks the drawing code in guest RAM. Both known layer layouts
use the M!X decoder and a per-slice RGB565 palette. Opaque spans can emit
two pixels per byte. Transparent pixels resume the layer walk, and masks,
blending, live RGB565 and rotated sprites keep their specific sampling rules.
The guest can interrupt a draw at the same pixel as before. A label row
requires matching layer records and flash generation for reuse. The
early Fantasy variant with a shorter layer walk has a separate cycle table.
The USB trace counts changed frames submitted to the display worker per
second and the total completed fills since launch. The 40 Hz display limit
applies to ordinary updates. A static picture needs no new frames.

Smooth groups completed windows and scans for direct RAM writes. The
English patcher's direct-colour path still captures completed fills.
Wonder Garden retains its own room, button and audio hooks. AMOLED can
prepare large rectangles before internal DMA transfers if PSRAM permits.
The camera bar is overlaid one DMA strip at a time. LCD keeps its batched
transfer. The game clock, radio protocols and growth rules are unchanged.

Run `bash tests/t18_host/check.sh` on Linux to compare the two samplers.
Optional positional arguments are local 8 MiB cartridges to replay.
The test firmware contains no ROMs or saves. Hardware timing, sound output
and panel behaviour need on-device checks.

## R58 · Blue Lock training and standby checks

Extract the incremental ZIP over R57, or unpack the full sources into an
empty folder. Use `FAST_UPDATE.cmd` on AMOLED 2.16 or `FAST_UPDATE_LCD.cmd`
on LCD 1.54. Keep your ROM name and save. This update leaves the cartridge,
save format, partitions, build scripts and audio configuration unchanged.

### Playing

- **Button sequence.** The movement phase can complete a pose and start
  the next pass immediately. R57 waited for a quiet timer loop, which
  merged the center pose with the first step and the last step with the
  button list. R58 presents those completed passes separately. Each pass
  still includes all its layers. In the first test round the display
  received eight pictures instead of six, including the list.
- **Football.** The trajectory selects a reload of 7, 10 or 13 ticks at
  64 Hz. The nominal intervals are 109.375, 156.25 and 203.125 ms.
  Drawing and panel transfers affect the time between visible positions.
  Seven intervals on the incoming left arc measured 1.102 s on the host
  in both R57 and R58. The corresponding stretch in the handheld recording
  around 15:03.4–15:04.5 takes about 1.1 s. The test covered 121 advances
  across the three reloads. The cycle budget and ball timings stay unchanged.
- **Weights.** This build intentionally limits physical A to the visible
  prompt. The cartridge checks the button at 20CBAD and can increment
  RAM 0256 even with the glyph hidden. The input queue now tags each press
  with the prompt the panel delivered. The worker checks the current
  layer before passing it on. This also catches the early disappearance
  of the glyph on the tenth press. Tap repeatedly while A is visible.
  A held through the blank interval needs a release and a fresh press.
  The cartridge still decides the score, thresholds and result.
- **Standby.** Only B wakes the screen manually. The cartridge routine
  copied to 0D08 reads the key port twice with mask 0040. The standby
  port mask is FFBF. RTC and alert wakes are independent.

### Performance and diagnostics

The compositor now handles more hidden and clipped rows, merges the two
row-address divisions for aligned doubled sprites and finishes common
forward palette pairs directly. It accounts for their original cycle costs.
Panel comparison uses the union of the LCD write windows and falls back to
the full frame on initial presentation, restore or invalid bounds.

| Game | R57 interpreter dispatches | R58 interpreter dispatches | Reduction |
| --- | ---: | ---: | ---: |
| Football | 5,412,721 | 4,007,518 | 26.0% |
| Button sequence | 6,147,632 | 3,986,561 | 35.2% |
| Weights | 6,384,105 | 4,083,474 | 36.0% |

These counts cover 25 seconds from confirming each training game with
no further input. They measure interpreter work on the host. Physical
frame times depend on the board and screen.

On session exit, USB lines beginning with `[NANO] R58 ball` group adjacent
fully on-screen positions by reload. Each line gives the interval count,
average and longest interval in microseconds at presentation. Pauses,
clipped positions and missed transfers break the sequence. No SD logging
or additional timer is required.

### Validation

- The optimized and general interpreters agreed on all 219 captured
  frames across three test routes, including timestamps, picture checksums,
  sampled game counters and buzzer transition traces. A separate check
  compared 186,347 accelerated cases to direct instruction execution.
- Three sequence rounds checked every side change, the final pose and the
  list. The first also exercised a successful AA. In separate weights runs
  with a 15 ms presentation delay, invisible taps and holds scored zero.
  Timed 8 ms taps scored 38. Both runs covered all ten prompts.
- All eight combinations of A, B and C were checked through normal standby
  and again with the host sleep filter bypassed. Both paths required B.
  Continuous and deferred 24-hour runs agreed on RAM, writable sectors,
  790 frames and 103 buzzer changes. A training save from R57 resumed.
- Simulated AMOLED and LCD panels passed the three games in default and
  FULL sizes. The host tests also covered save recovery, low-memory ROM
  streaming, the C portrait, address and undefined-behavior sanitizers
  and 32-bit object compilation. The ESP32-S3 binaries, physical display
  latency, flash size and speaker still require an ESP-IDF build and boards.

Run [the host regression](../tests/nano_r55.cpp) with your own cartridge
and the optional `day` argument. Build again with `-DNANO_REFERENCE` to
check the general interpreter.

## R57 · Blue Lock timing and sound

Extract the incremental ZIP over the R56 project or use the full source ZIP
in an empty folder. Run `FAST_UPDATE.cmd` for AMOLED 2.16 or
`FAST_UPDATE_LCD.cmd` for LCD 1.54. The incremental ZIP contains source files.
The existing ROM, save format, board layouts and flash scripts stay the same.

### Game speed

R56 allowed 10,000 dispatches per half millisecond. A whole accelerated
sprite span could cost one dispatch. The time spent in the cartridge's
draw routines effectively disappeared.

R57 charges unSP cycles for ordinary instructions and the work replaced by
each drawing helper. It carries excess cost into the next slice and drops
unused idle credit. One budget covers startup, menus, C, training and play.
The 64 Hz game interrupt, 2 Hz clock and 500 µs sound service run separately.
The ROM still chooses when to change image, accept input and enter standby.

The model uses 23,750 interpreter cycles per 500 µs, calibrated from the
handheld footage. That is an effective budget including the cost of drawing.
The ROM image alone does not establish the board's physical clock or every
memory wait state. The C sequence is a timing check. There is no special
delay for the face or any other picture.

| Interval | R56 host | R57 host | Handheld footage |
| --- | ---: | ---: | ---: |
| C, first black frame to next black frame | 3.734 s | 5.125 s | About 5.1 s, near 08:12–08:18 |
| Fully drawn portrait until black | 1.039 s | 1.079 s | About 1 s |
| Intro, first double cue to end of the group | 4.654 s | 5.091 s | About 5.08 s |

During an awake overrun, the worker services the clock and buzzer while
holding back overdue foreground work. It also waits for an occupied panel
mailbox if another picture is ready or a transfer exceeds 32 ms. A slow
board can still stretch the scene. The worker does not repay that delay
by rushing the next poses. Timed sleep continues to use the standby loop.
The USB summary includes peak awake backlog and time spent pacing in µs.

### Drawing and sound

- The Nano checks a small table before trying specialized routines. It
  copies valid contiguous LCD rows directly and handles common RAM loads,
  stores, layer links and simple timer ticks in fewer interpreter calls.
  Fallbacks remain for other accesses and sound changes.
- The worker publishes the current buzzer gate's remaining time together
  with its timestamp. The DAC can finish an active beep through a late
  frame and stop at the timer boundary. Projection is limited to 128 ms.
  The buffer target is 32 ms. A new attack can still arrive late during a
  stall. No audio asset, pitch or sound profile has been changed.

### Checks on a host computer

- In three 79 s routes, the optimized core and the general interpreter
  produced the same 478 frame checksums and times, input states and 923
  tone changes. Inactive stack scratch can differ at interrupt boundaries.
  With the same timing model, the additional fast paths reduced calls to
  the general instruction decoder from 62,209,145 to 40,438,007 (35%).
  This measures decoder work. Board CPU usage and FPS require hardware.
- Six runs of 31 taps each checked both the entry and active phases of all
  three games. The queue captured both edges of all 186 simulated 8 ms taps.
  During active training, mean time to the cartridge latch was 8.39, 37.42
  and 35.87 ms respectively. The longest wait was 168 ms during drawing.
  The physical buttons still work during transfers. The game reads each
  queued change on its own scan. Touch remains disabled for Nano.
- The host DAC test used a constant test carrier and the cartridge's gate
  times. A simulated producer delay split 151 audible groups into 165 on
  R56. The same test returned 151 on R57. Four final routes retained their
  572 groups across the four audio modes with synthetic delays. This does
  not measure the physical speaker.
- Continuous and deferred 24 h runs matched on RAM, flash, 790 frames
  and 103 sound changes including their timestamps. A training save from
  R56 resumed with matching RAM, picture and writable flash. Both board
  profiles passed simulated panel, menu, sleep and backup recovery checks.

Run the command in [the host regression test](../tests/nano_r55.cpp)
with your own Blue Lock image and the optional `day` argument. Repeat
with `-DNANO_REFERENCE` to bypass the optimized paths. Hardware timing,
acoustic response and the linked ESP32-S3 image size remain unverified.


## R56 · Blue Lock controls, drawing and audio

Extract the incremental ZIP over either R55 source package, including the
version with the OTA size fix. The full ZIP works in an empty folder.
Use `FAST_UPDATE.cmd` for AMOLED 2.16 or `FAST_UPDATE_LCD.cmd` for LCD 1.54.
`01_BUILD_INCREMENTAL.cmd` builds both targets. Keep your existing ROM name
and save. This version keeps the flash layout and snapshot format.

- Physical A, B and C work during all three training games. C is passed
  through on press in training. Outside training a short C is sent on release
  and holding C alone for two seconds opens the Nest menu. No touch regions
  are mapped to the cartridge.
- A queue delivers press and release edges separately at actual GPIO reads.
  The board still debounces the switches. For this verified image, execution
  proceeds from the stored candidate directly to the ROM's acceptance routine,
  skipping the redundant three-tick wait. This affects input response only.
- The compositor calculates source offsets and visible spans faster and
  leaves palette handling and final drawing with the cartridge. Unsupported
  descriptors take the interpreter path. The new paths operate on the
  existing buffers. No changes to the game clock, standby timers or LCD scaling.
- The tone generator uses one PWM period per reload. Enhanced and Piezo
  use a Nano response estimated from isolated prompts in the supplied video.
  A 0.4% pitch trim applies only to those two profiles. The audio queue
  targets 16 ms of buffering while active. The codec still needs time to
  start after power saving. Original and Filtered keep their own waveforms.
- The USB summary reports panel updates and the maximum pending emulation
  time in microseconds while awake. It excludes timed sleep replay.

### Checks on a host computer

The cartridge identifies itself as GPCE200A. The emulator supplies a 64 Hz
periodic interrupt and a separate 2 Hz clock. During the scripted intro the
game changes frames at 125 ms intervals in one section. Idle frames are
typically about 516 ms apart. Frame cadence varies by scene. The video also
has variable spacing, so no global speed multiplier is applied.

A 48 s replay from startup through the first training game used 13,082,392
interpreter loop iterations compared with 27,755,005 in R55. All 121 frame
checksums matched in order. This measures CPU work on that route. It does
not give a hardware frame rate.

Run the command at the top of [the Nano regression test](../tests/nano_r55.cpp)
with the same cartridge and the optional `day` argument. All three games
accepted 31 simulated taps each, including repeated A and B and the final C.
Each tap lasted 8 ms at the queue input. With 1 ms host steps the mean delay
to the ROM input latch was 8.61 ms and the maximum was 16 ms. Physical key
debounce, scheduling and panel presentation add time on the device.

The continuous and deferred 24 h runs matched on all 790 displayed frames,
103 tone changes and timestamps, RAM and writable flash. A training snapshot
made by R55 also resumed with matching display, RAM and flash. Both board
profiles passed simulated panel and menu tests. The ESP-IDF firmware size,
on-device speed, acoustic response and switch latency still require hardware
verification.

## R55 · Tamagotchi nano Colorful Blue Lock

Extract the incremental archive over the R54 project, keeping its directory
structure. The full archive can also be extracted into an empty directory.
Use `FAST_UPDATE.cmd` for AMOLED 2.16 or `FAST_UPDATE_LCD.cmd` for LCD 1.54.
`01_BUILD_INCREMENTAL.cmd` builds both targets. The build scripts are unchanged.

The new machine shares the project's unSP interpreter. It handles the Blue
Lock cartridge's SPI banks, writable overlay, three input pins, native timers,
buzzer and 128×128 display. The loader checks the immutable region separately
from the player sectors. A different program revision may require another port.

CPU 1 runs the cartridge and publishes completed images to CPU 0. The panel
uses the existing strip transfer and damage tracking with independent Nano
picture settings. There is no interpolation. Audio uses the Nest tone queue,
with Enhanced as the initial setting. Power saving follows the cartridge's
standby loop. On battery, the board can sleep until just before the next
minute check, then process the intervening ticks before delivering a wake key.
The ROM decides when to present an alert. USB keeps the board awake for logs.

### Validation

Run `tests/nano_r55.cpp` on a host using the command in its header and your own
cartridge. The optional `day` argument compares continuous execution against
timed naps. Tests cover game startup, the clock, food, training, oscillator
edges, rollback of damaged loads, blank player sectors and the limited-memory
path. A fresh game produced the same 790 frame checksums, final RAM and
writable flash in both 24-hour runs. The timing of all 103 buzzer transitions
matched. The panel and worker tests used simulated hardware. Physical timing,
loudness, power consumption and the final ESP-IDF firmware build remain unverified.

## R54 · D-3 and 25th rendering, Digivice audio

Apply the incremental ZIP at the root of R53 or extract the full source
package separately. Use `FAST_UPDATE.cmd` for AMOLED 2.16 and
`FAST_UPDATE_LCD.cmd` for LCD 1.54. Existing saves and settings work as
they are. No ROM rename, cache reset or change of video mode is required.

- The D-3 and 25th now use the same two-task renderer, palette checks,
  tile layout, opacity shortcuts and guarded display transfers as D-Ark.
  Smooth keeps short movements of adjacent 25th walking cels and small
  D-3 labels. The native picture takes priority during heavy effects.
- The CPU verifies each routine in the cartridge before enabling a
  shortcut. The timer checks include its absolute return destination.
  Each model retains its own input, motion and screen geometry.
- During a late DAC interrupt, the mixer can hold up to 640 samples of
  the other channels and fill in the missing part when the data arrives.
  This uses an optional 2.5 KiB of PSRAM. With no scratch space the
  synchronous mixer stays available. A stopped stream cannot borrow
  samples from the next cue. The game clock runs normally.
- The existing 32 kHz output ring keeps the actual gap between consecutive
  queued cues. Its startup target for sustained Digivice sound is 112 ms,
  up from 96 ms for D-Ark music and 72 ms for other sustained sounds.
  A cue ending before the target drains on completion. Tone profiles,
  volume, sample rate, the Tamagezi reserve and audio task priority stay
  unchanged.
- [Windows USB monitor](../tests/DIGIVICE_USB.cmd) supports both boards.
  Each pause identifies the model and board. The new counters separate
  recovered DAC samples from the gaps preserved between sound cues.
  The older `DARK_USB.cmd` command remains usable.

[Interpreter and DAC tests](../tests/digivice_r54.cpp) compare relocated
routines with single steps and exercise both channel deadlines.
[PCM tests](../tests/digivice_audio.c) cover a cold codec, short cues,
counter wrap, a full buffer and delayed producers. The [two-thread
test](../tests/digivice_r53.cpp) and [host timing tool](../tests/digivice_pacing.py)
accept any supported cartridge supplied by the owner. Host timings
exclude physical SPI, SD and speaker latency.

## R53 · D-Ark dual-core rendering

Apply the incremental ZIP over R52, including the ESP32-S3 hotfix if
already installed, or use the complete sources. The incremental ZIP
also contains the fix. Use `FAST_UPDATE.cmd` on AMOLED 2.16 or
`FAST_UPDATE_LCD.cmd` on LCD 1.54. Saves and settings are compatible.

- Both Native and Smooth use the existing UI task on core 0 to draw
  prepared sprites, apply transforms and capture changed rows. Core 1
  handles cartridge instructions, timer and sound interrupts, input,
  writable overlays and SD reads. Audio output still has higher priority
  than the UI. No new permanent task or full-screen buffer is allocated.
- One atomic claim is available per frame. Before replacing a source,
  changing the view, parking or stopping, core 1 completes unclaimed work
  or waits for an in-progress draw. The panel only receives a complete
  mailbox. The R47 notification and DMA buffer lifetime rules still apply.
- Visible sources are resolved before handoff. A covered background in
  battle can be omitted only after verifying a full opaque layer with
  the current palette. Missing or uncertain sources use the local path.
  Identical views can keep the previous picture. No new SD prefetch.
- Six more instruction patterns reduce interpreter dispatches. The
  timer, instruction count, sample rate, filtering and game speed are
  unchanged. Digivice 25th and D-3 retain synchronous rendering.
- The USB monitor accepts CPU0 composition, wait and queue timings.
  Compare guest cadence, panel activity, late intervals and DAC gaps
  together. The two cores can overlap, so their elapsed times do not add.

### Host checks

[Two-thread comparison](../tests/digivice_r53.cpp) checks native pixels,
damage bounds, battle controls, tween buffers, register state, memory and
audio against the synchronous path. It also exercises a cross-sector
sprite, a dirty overlay and ownership changes. [CPU checks](../tests/digivice_r52.cpp)
cover all 16 short instruction patterns. Both files include build commands.

[The pacing probe](../tests/digivice_pacing.py) uses a user-supplied
D-Ark Red cartridge and checkpoint. `fps` measures guest boundaries and
`completed_fps` measures the corresponding pictures at the memory sink.
`completed_late` counts intervals over 55 ms. These tests cannot measure
a real ESP32-S3, SD card or panel bus.

## R52 · D-Ark timing and CPU work

Apply the incremental sources over R51 or extract the complete sources in
a separate folder. Use `FAST_UPDATE.cmd` on AMOLED 2.16 or
`FAST_UPDATE_LCD.cmd` on LCD 1.54. Keep your ROM, save and display settings.

- A live D-Ark CPU slice can end just before a long recognized operation.
  The next slice services pending interrupts and resumes at the same
  instruction with a full budget. Ten additional instruction sequences
  handle frequent register, stack, memory and branch operations.
- A late host wake can stop at the cartridge's pending timer deadline and
  carry the rest of the elapsed time to the next turn. For the verified
  D-Ark routine the wait calculation also accounts for its extra tick at
  16-bit wrap. The cartridge still controls animation and game timing.
- The renderer compares palette banks in blocks. D-Ark can skip rebuilding
  motion data for unchanged images and reuse fully opaque scaled rows
  under matching clipping conditions. The R47 DMA guards remain in place.
- The Digivice mixer visits active voices in order and handles pairs of
  output samples together. Volume, filtering and sample rate are unchanged.
- The USB report adds `ROM cadence` alongside the existing session rate.
  Only completed ROM frames count toward cadence. Smooth poses are separate.

### Host checks

[CPU, timer and audio tests](../tests/digivice_r52.cpp) use an existing
D-Ark Red image. The [pacing probe](../tests/digivice_pacing.py) uses the
host clock, an in-memory panel and a local checkpoint. It reports native
cadence, interval lengths and processing time. Use `budget` to check
processing time within 50 ms and `within50` for actual intervals within
50 ms. The two counts can differ when the host sleeps or the game waits.
These measurements do not establish frame rates on a physical ESP32-S3.

## R51 · D-Ark battles and evolution

Apply the incremental sources over R50 or extract the complete sources in a
separate folder. Use `FAST_UPDATE.cmd` on AMOLED 2.16 or `FAST_UPDATE_LCD.cmd`
on LCD 1.54. Keep your ROM, save and display settings. No reset is required.

- Ten verified routine entry points and two short instruction patterns reduce
  interpreter work on sprite groups, transforms, effects, palette changes
  and music playback. Unsupported cases fall back to the interpreter.
- The sound routine preserves individual FIFO writes and their order. The
  mixer, sample rate, game clock and input handling are unchanged.
- A complete D-Ark redraw without a tween can skip layers hidden behind a
  verified opaque plane. Geometry and every pixel are checked against the
  current frame. Partial updates, interpolation and the R47 transfer guards
  keep their previous paths.
- The USB report retains the strict 20-interval measurement. It also counts
  spans up to 1.01 seconds and over 1.25 seconds and reports the longest run
  of frame intervals above 55 ms. Capture one scene per report when possible.
- [Host regression tests](../tests/digivice_r51.cpp) exercise routine
  boundaries, instruction sequences and layer coverage. Timing on both
  physical boards still needs to be measured.

## R50 · D-Ark performance and USB frame timing

Keep the same ROM, save and video settings on AMOLED 2.16 and LCD 1.54.
Install the incremental source package over R49 or build the full source
archive in a separate folder. Use the same FAST_UPDATE command as before.

- Fifteen more D-Ark code locations can use native routines for list walks,
  sprite positioning, transforms, angle calculations and palette changes.
  Each requires a matching code signature and valid live operands.
- The D-Ark interpreter can combine three short instruction patterns.
  Timings and instruction limits still follow the guest. Unsupported
  patterns use the existing interpreter.
- The USB monitor counts overlapping windows of 20 game frame intervals.
  Each completed frame advances the window. A pause clears the history.
  Interpolated pictures do not affect the counters. A high count within
  one second can still hide individual stalls. Check the longest gap too.
- No changes to audio output, display transfers, interpolation, controls,
  cartridge files, save format, sleep timing or game speed.

The new comparison test is in [digivice_r50.cpp](../tests/digivice_r50.cpp).
It requires your own unlocked Red cartridge image. Host timing results
do not establish sustained performance on either ESP32-S3 board.

## R49 · D-Ark frame pacing on AMOLED 2.16 and LCD 1.54

Keep your ROM, save, video settings and usual update command. R49 keeps
the R47 panel transfer safeguards and the R48 scene optimizations. The
panel driver, audio path, game clock, input mapping and save format are unchanged.

- Fifteen D-Ark code locations can now use native operations for resource
  searches, emulated RAM fills, sprite parameters and motion calculations.
  Each operation checks the cartridge code, input ranges and instruction
  budget. The interpreter handles cases outside those checks.
- A frequently changing allocation path runs directly without filling the
  computation cache with short-lived results. Cache sizes stay the same.
- The USB summary counts intervals between game frames, including static
  images. It reports how often long intervals overlap with page reads or
  motion and gives details for the longest one.

### Verification

In 12 alternating runs per version across 12 D-Ark Red scenes, the weighted
host CPU time per frame fell by 10.7% compared with R48. The emulated CPU
required 13.7% fewer dispatches. ESP32-S3 frame rates still need measurement.

The host comparison matched all 10,819 source frames and 17,442,832 audio
samples per mode in Native and Smooth. The simulated single-buffer AMOLED
test at 3× with Matrix completed 199,319 transfers with no pixel mismatch
or early buffer reuse. The new test in [digivice_r49.cpp](../tests/digivice_r49.cpp)
checks the accelerated code against the instruction interpreter using
your own matching Red cartridge image.

## R48 · D-Ark scene preparation on AMOLED 2.16 and LCD 1.54

R48 keeps the R47 panel handoff, SPI completion checks and separate UI
notification bit. Only version labels changed in the session code.
There are no changes to video modes, controls, audio, saves, frame timing,
or the Windows update commands. Keep using your current ROM and save.

- The D-Ark CPU can batch three passes over live scene objects, allocation
  of free slots, forward copies of small records and preparation of tile
  offsets and scale factors. It reads the current state on every pass.
- The fast paths require matching cartridge code and valid operands. They
  charge the original instruction count, including branches and stack
  operations. Unexpected inputs or a short time slice use normal execution.
- The D-Ark ratio helper makes a reserved part of the computation cache
  available to other calls. All cache hits still check the inputs. The
  allocation is unchanged.

### Verification

On the host, D-Ark Red produced identical 128 × 128 images, audio samples
and CPU trace records to R47 across 10,819 frames per mode in Native and
Smooth. The replay includes walking with companions, menus, Card Slash,
battle and Crimson Mode. The separate panel regression exercises early
notifications with one and two buffers. The standalone test in
[digivice_r48.cpp](../tests/digivice_r48.cpp) checks 65,000 inputs against
the single-step CPU. Its first lines give the build and run commands.

Host measurements cannot establish sustained speed on the physical ESP32-S3.
For hardware timing, run the optional USB monitor in `tests/DARK_USB.cmd`
and hold C during play. Compare the ROM rate, panel posts, worker times,
DAC gaps and drain errors on the same scene and video setting.

## R47 · D-Ark display on AMOLED 2.16

While the screen was receiving a strip, a pending notification to the UI
could end the adapter's wait early. With one buffer, the next strip could
overwrite pixels still in use. A change of width could turn part of the
clock into horizontal marks or leave part of a name on the next picture.

- Frame notifications now use a separate bit on D-Ark. Native, Smooth
  and full retries submit the strip asynchronously. The UI checks SPI
  completion before touching that memory again. A second buffer can
  still be filled while the first transfer runs.
- Screen handoff from the menu and wake also check for pending writes.
  The optional `tests/DARK_USB.cmd` reports which buffer paths ran.
- The LCD drawing path, guest code, audio, controls and save format are
  unchanged. Existing `FAST_UPDATE.cmd` and `FAST_UPDATE_LCD.cmd` work as
  before. No ROM reset or microSD cleanup is needed.

### Verification

The host regression in `tests/digivice_panel.c` uses a pending UI event
and the rectangle sizes observed during clock setup. It fails on the R46
single-buffer path and passes on R47. Tests include delayed completion,
a failed final transfer, clipping, colour effects and memory handoff.
The simulator checks the display contents after a transfer. Physical
scan timing and performance on the ESP32-S3 still need a device test.

## R46 · D-Ark display test for AMOLED 2.16 and LCD 1.54

- Both displays use the R43 row grouping again. The R45 column planner also ran in Classic mode. R46 removes that planner and the Panel Scan selector. The old preference is left in storage and ignored.
- On AMOLED, the UI can fill a second strip while the first is in flight. It checks completion before sending that second strip and before lending the memory to ESP-NOW. After a failed transfer the UI retries the full visible picture with blocking writes. If the bus remains busy, the next attempt waits for confirmation before using the buffers.
- The D-Ark Red core keeps the CPU and sprite optimizations from R44 and R45. Shake battles, directional input, FULL, the audio mixer, guest timing, save format and standby are unchanged from R45.
- A raw USB message on pause reports the active video mode, shape, zoom and colour settings. The original filtered build reader still reports the revision and the standard performance counters.

### Host verification

- Compared 10,819 complete D-Ark Red pictures in 13 scenes against R43. Native pictures and the final pictures with Smooth enabled matched byte for byte. At 3× the mock displays received the same regions in the same order as R43. FULL was checked against a centred crop.
- The panel tests in `tests/digivice_panel.c` delay completion and inject failures, including a pending transfer at shutdown. Run them once for each board as described at the top of that file.
- These checks cover software output. Physical scan timing, sustained frame rate, audio and ESP-NOW on the devices need testing. Start on AMOLED with Native, Square and 3×. Leave the reference LCD on R43 during the comparison.

## R45 · D-Ark battle input and display updates

- The accelerometer now emulates the data-ready status register during a shake clash. Each accepted interrupt exposes one fresh XYZ sample. The game still decides the outcome. Walking keeps the 25-sample FIFO. Disabling the step counter leaves battle input available.
- The UI can read the sensor between DMA transfers on both boards. The emulation worker consumes a fresh sample between CPU slices and waits for an in-flight sensor read to finish before saving. Older D-Ark Red saves can resume an active shake prompt.
- D-Ark compares row and column plans for a changed picture. On AMOLED, Picture → Panel Scan offers Auto, Reverse and Classic. Auto follows the panel rotation and writes strips of whole game pixels. The game area stays visible when closing the quick menu.
- Verified D-Ark accelerometer routines, coordinate calculations and multiword shifts have bounded fast paths. Division loops update the guest state at the exact instruction boundary. Unknown code and partial transfers use the interpreter. This revision adds no extra full frame buffer and keeps the audio mixer, game clock and button assignments unchanged.

### Host verification

The D-Ark Red test in `tests/digivice_r45.cpp` reaches a shake battle from boot using a user-supplied unlocked cartridge. It checks stillness, each axis, simulated display stalls and saving during the prompt. It also compares register, scratch RAM and peripheral results with single stepping. Run the panel tests in `tests/digivice_panel.c` for both board configurations. The tests check final pixel values, strip order and transfer bounds. Physical panel scan timing, sensor calibration and frame rates still require device testing.

## R44 · D-Ark Red and Digivice displays

- Digivice standby sets brightness to zero before panel sleep. A failed wake transfer leaves the LCD backlight off until a complete redraw succeeds. When the last transfer fails on a still image, the worker can request a full redraw after 50 ms. Motion sensing and the cartridge's wake logic remain active.
- Picture → Size adds FULL on both boards. LCD displays the central 240 × 240 of 256 × 256 and AMOLED the central 480 × 480 of 512 × 512. The hit targets in the D-Ark battle pad follow the scale. The third size remains the default. The original screenshot, button assignments, audio settings and save format remain unchanged.
- D-Ark waits briefly at a pause boundary for the palette paired with a new sprite list. A save that already contains a pending palette waits for the complete frame on resume. USB reports `pending palette on restore` and counts `full retries`. Keep existing saves when upgrading.
- The D-Ark compositor copies a complete first layer directly when it verifies coverage and opacity. It reuses space in the existing cache to check exact palette contents before reusing larger textures. It blends pairs at half opacity with the original channel rounding. A verified coordinate division helper runs only when the guest instruction budget covers it. Other cases use the interpreter.

### R44 verification

Use the host commands in [digivice_r44.cpp](../tests/digivice_r44.cpp), [digivice_r43.cpp](../tests/digivice_r43.cpp) and [digivice_panel.c](../tests/digivice_panel.c). The first two require a personal unlocked D-Ark Red dump. The panel test uses a mock display and runs without a cartridge.

- The map and encounter test compared 2,510 frames against a full redraw with the optional caches and division shortcut disabled. CPU, memory, pixels and audio checks passed. All 14 restores captured during a pending palette produced the expected first complete image.
- The four-way challenge reached CLEAR! in all four sizes, in Native and Smooth. Reversed horizontal inputs failed to advance the corresponding prompts.
- Five interleaved runs per revision on one x86-64 core compared 12 Native sequences totalling 10,654 frames per run. The same scenes produced matching pixel signatures and no recorded DAC gaps. Frame-count-weighted CPU time fell 20.8% in composition and 3.1% overall in this test. The short menu sequence took 1.0% more total CPU time. These figures exclude physical display transfers and do not predict FPS on either board.
- Mock panel tests included repeated standby, failed transfers and recovery on both board paths. Visible flicker, tearing, power draw, audio and frame pacing still need on-device checks. Native remains the recommended mode.

## R43 · D-Ark Red

- The left and right sides of the touchscreen now send the same two switches as physical A and B. The four-way battle challenge accepts an immediate press on either side of the screen or directly on the two lower side buttons shown by the game. Top and bottom inputs, physical buttons and Card Slash keep their timing.
- Square fills the game viewport with the centred 90 × 90 startup image at 128 × 128. Only the verified four-cell BANDAI screen is enlarged. Round retains the original padding. The opening fade, game clock and save format are unchanged.
- The same 608 KiB pixel pool now holds 64 large textures on D-Ark, up from 48. The decoder expands two pixels per lookup on 64 × 64 unflipped 4-bit graphics and identifies opaque rows on the first pass. The other models keep the previous pool layout. The display transfer and sound paths are unchanged.

### R43 verification

Run the command at the top of [digivice_r43.cpp](../tests/digivice_r43.cpp) with a personal unlocked Red dump. The test boots the cartridge, walks to the Area 1 stage 4 boss and uses a fixed touch sequence. It checks each prompt and the final CLEAR! frame. Both horizontal negative controls leave the requested direction on screen. Each scale from 1× to 3× passed in Native and Smooth on the host, including a run without the optional texture cache. The 3× tests also compare guest state and every frame against a fresh full redraw.

The table compares the R42 and R43 host runs of the same Native sequences. Times are the median of five runs of mean CPU time per frame in the compositor, on one x86-64 core. The tests include the same guest commands and verify matching frame signatures. They exclude the physical display.

| Scene | Frames | R42 decodes | R43 decodes | R42 composition | R43 composition |
| --- | ---: | ---: | ---: | ---: | ---: |
| Area 1 stage 4 boss | 2,000 | 10,669 | 8,187 | 53.59 µs | 48.98 µs |
| Lynxmon | 1,400 | 7,575 | 5,877 | 53.70 µs | 48.48 µs |
| Crimson Mode | 1,200 | 2,360 | 1,793 | 23.78 µs | 21.01 µs |
| Card | 460 | 1,670 | 1,663 | 18.01 µs | 17.62 µs |
| Idle | 1,200 | 116 | 116 | 2.30 µs | 2.27 µs |

Total host CPU time per frame, including emulation and test checks, changed by less than 2% in either direction. These measurements do not predict device FPS. Physical touch, speaker output and panel tearing still require board testing.

## R42 · D-Ark Red

- Native and Square are the initial D-Ark settings. Square handles both colour banks and expands the central menu by one third. Only the verified Crimson Mode background and digital wipe layers receive a separate crop. Card confirmation rings, sprites, fades and command timing remain under ROM control.
- Smooth keeps interpolation for simple motion and menu scrolling. Changing background planes, oversized moves, missed presentation slots and complex effects use complete native frames. The panel planner chooses up to eight ordered windows. On AMOLED, a wider first transfer can reduce a full 3× unfiltered picture from 24 transfers to 16 when contiguous internal memory permits. LCD retains its own downsampler.
- Music gets up to 96 ms of startup buffering. Other sounds keep the 72 ms target. Automatic checkpoints wait until the active soundtrack drains. Explicit exits, sleep and the low battery path keep their usual save rules.
- D-Ark gameplay uses A for left/back and B for right/confirm. R42 reversed the horizontal touch shortcuts and C chords. R43 replaces those touch shortcuts with dedicated left and right inputs. Vertical touch, Card Slash and Nest controls keep their original mappings.
- VS Others remembers one confirmation for up to six seconds during discovery. The D-Ark can lend working RAM and the SD staging buffer to Wi-Fi while the link is open. On PenC select **Battle → Connect → Digimon**. Press B on one side when both show Battle.
- The Digivice quick menu adds Reset ROM, Export Save and Screenshot. The existing flash and save format are preserved.

## Verification

Run `tests/digivice_r42.cpp` with a personal unlocked D-Ark Red cartridge. It walks through the menu, cards, the Crimson Mode viewer, a step-triggered encounter and a battle. It compares the optimized output against a second cartridge with full redraws and no decoded texture cache, including RAM, registers and PCM. The regression also checks reboot and RAM relocation. `tests/digivice_audio.c` simulates an 80 ms producer pause. `tests/digivice_panel.c` checks both panel configurations against independent pixel sampling. The link harness supports delayed discovery with the `late` argument.

Host tests cannot measure physical tearing, radio range or audio output from the speaker. The AMOLED board exposes the synchronization signal only on a test pad. Hardware validation is still needed.

---

# Rurounik R41 · AMOLED 2.16″ and LCD 1.54″

Based on [TamaNest 1.16.2 by WavieGotchi](https://github.com/WavieGotchi/TamaNest). [R41 source](https://github.com/Rurounik/TamaNest/tree/wavie-1.16.2-r41) · [USB installation](../README.md#installing) · [Windows build](../README.md#build-on-windows)

## P's and Pocket Designer

The P's can receive items from the Pocket Designer and the Kanto Station over ESP-NOW. The Designer has an English menu overlay with a Japanese option. Place your own dumps in `roms/COLOUR TMGC/PS/`.

R41 fixes a long **AWAY** wait after a Designer shop transfer. The receiver now reads the current emulated flash, including pages changed by patches installed through the DLC menu. It checks the shop and delay routines before shortening the visit. Other peers and unknown code keep their original timing. The P's handles the return and gift animation as usual. Update the receiver if the Designer already runs R40.

The timing fix was tested in emulation with simulated page mappings. The exact translated save and physical transfers still need testing.

## Other additions since R15

- Digivice Color Evolution supports the 25th, D-3 and D-Ark families, motion input, D-Ark touch card swipes and ESP-NOW battles. Native is the default. Smooth remains experimental.
- Tamagezi EN adds Colour VPets, picture and audio controls, EZ tools and ESP-NOW.
- Pocket Pikachu and Pocket Pikachu 2 add step counting, touch controls and pixel options under CLASSIC OTHER.
- Digimon Bank and Digidex from R15 remain available. This edition also includes wake, audio and night-time behaviour fixes for Digimon Color, Pendulum Color and M!X.

The new cores and accessories are in beta. Supply your own game data. The online updater follows upstream releases.

# AMOLED 2.16 R07 for TamaNest 1.16.2

- Pendulum Color 8 (Celestial Walker) and 9 (Astral Sentinel) work with the 231024A BIOS.
- Digimon Bank stores the full native backup record and checks the edition on withdrawal and swap.
- The Digidex tracks 32 partners in PenC 8 and 33 in PenC 9. Each native album displays 31 entries.
  Apollomon Whispered, Ceresmon Medium and Mervamon share entries with their base forms.
- Older Bank data is upgraded on the first write. Back up the saves folder before updating
  if you want to keep the option to return to R06.

# TamaNest 1.16.2

**Thank you, Rurounik,** for the battery and speed work in this update.

## Fixes

- **P's: DLC games and VDPs froze** when started (for example PETALGET or the Royal Change VDP). This was a mistake
  in how TamaNest kept track of the game's flash; they now run.
- **Meets/On: DLC folders several levels deep restarted TamaNest** when opened. Folders can now go up to 12 deep.
- **Screenshots:** on the LCD 1.54 a screenshot could slow the game down, stop the buttons from working and leave a
  file that could not be opened. Screenshots now save in well under a second, and an interrupted one no longer
  leaves a broken file.
- **WI-FI TRANSFER:** if the SD card cannot be read, the page now says so instead of showing an empty folder.

## Improvements

- **Better battery life for the M!X, Digimon Color and Pendulum Color** while the pet sleeps with the screen off
  (Rurounik's timed sleep). The Digimon Color's clock is checked so it keeps time, and the Pendulum Color's shake
  is steadier.
- **Faster drawing** in several colour Tamagotchis (Rurounik's work).
- **GAME SPEED:** in the colour Tamagotchis the screen now stays on for its normal time at x2 to x8, instead of
  switching off after a few seconds.
- **Classic toys:** menus and the pet appear whole again instead of being drawn across the screen.
- **CHECK ONLINE:** if the install question is left waiting, Wi-Fi switches off after 45 seconds to save the battery.
  Press B to reconnect and install.

# TamaNest 1.16.1

## Fixes

- **Digimon Color and Pendulum Color:** dumps of played cartridges no longer say CHECK 8 MB FILE. A cartridge keeps
  its saved pet in the ROM, so its file never matched a clean dump; it now loads with that pet.
- **English-patched Digimon Color ROMs** (Ver.1 to Ver.5) load and are listed with EN.
  The legacy Ver.1 fan modification keeps a separate save identity.

# TamaNest 1.16.0

**Thank you, Rurounik!** This update brings a lot of Rurounik's work into TamaNest: the Tamagotchi M!X, the Digimon
Color and Pendulum Color, and links between two TamaNests.

## New

- **Tamagotchi M!X** (20th Anniversary, Dream, Gift, Melody, Sanrio and Spacy ver.) in COLOUR TMGC: full speed,
  custom status bars that hide when the pet goes out, EZTOOLS (EZGOTCHI, EZCARE, EZGROW), the date follows the
  device's clock, and the pet's picture and age in the game list.
- **Digimon Color and Pendulum Color** in the new COLOUR DIGIMON menu: status bars with the hearts from your own
  ROM, the shell, LCD effects, screenshots, the quick menu and saves like the other games. Pendulum Color: shake
  the device for the pendulum. Put each game ROM in `roms/` and the toy's internal ROM (BIOS) in `bios/`
  (`internal_rom_221017A.bin` for the Digimon Color, `internal_rom_231024A.bin` for the Pendulum Color).
- **Connect two TamaNests:** the game's own connection menu works between two devices running TamaNest, over their
  radios, for the M!X and the Meets/On (no Wi-Fi network needed). The Digimon Color connection is in too, but still
  untested.
- **CLASSIC OTHER:** the Pokémon mini games and Pocket Pikachu have their own menu. The main menu only shows the game
  lists you have games for.
- **Pocket Pikachu:** touch near an edge of the screen for its D-pad and the middle for SELECT, with its clock, gift
  and coin icons. The toy itself reads its buttons only about twice a second, so TamaNest holds a quick tap until the
  toy has read it (no more lost taps).
- **SETTINGS > MENUS > SORT:** order the game lists by release year, A-Z or MOST PLAYED.
- **SETTINGS > ROMS:** ROM FOLDERS and FAST LOAD together. ROM FOLDERS also sorts the new toys into
  `roms/COLOUR TMGC/MIX/`, `roms/COLOUR DIGIMON/DMC/` and `PENC/`, and `roms/CLASSIC OTHER/`.
- **Translated classics** (P1, Angel, Digimon and others) are recognised by their contents, whatever the file is
  called, and listed with EN or MOD.
- **Lists:** hold C and press A to move up.

## Improvements

- **Game lists open quickly,** also the first time after switching on: TamaNest keeps them on the SD card
  (`saves/list_cache.bin`) and only reads a game again when its save has changed.
- **TONE:** every game now starts on ENHANCED (a tone you already chose for a game is kept).
- **EZGROW** updates the pet's age in years straight away on every colour toy, now including the M!X.
- **Shell pictures** also load in big games that leave little memory free.
- **Closing the quick menu** wakes a game that switched its screen off while the menu was open.
- **Uratama:** the Japanese dump is the original; the English patch is listed as URATAMA EN.

## Known issues

- The **Digimon Color / Pendulum Color connection** between two TamaNests has not been tested yet.
- **Pocket Pikachu** reacts slowly to its buttons, like the toy itself.
- **GAME SPEED** also speeds up the time before a colour Tamagotchi switches its screen off.

# TamaNest 1.15.0

## New

- **SCREENSHOTS in the main menu:** your screenshots, grouped by game with a small picture. Open one to see it
  large, then MORE > SEND TO PHONE: TamaNest joins your Wi-Fi and shows a QR code, and scanning it with a phone on the
  same Wi-Fi opens the picture (as a PNG) ready to save or share. MORE > DELETE removes it.
- **Screenshot button (LCD 2.16):** quick menu > SCREENSHOT puts a camera button on the screen; tap it to take a
  screenshot, tap the X to close it. Games that use touch themselves, and the LCD 1.54, keep the 3-second countdown.
- **CLASSIC DIGIMON:** the Digimon toys (V1-V4 with their English patches, D-Tector, D-Power) have their own menu;
  CLASSIC TMGC keeps the Tamagotchis and the other classics.
- **Pocket Pikachu (beta)** in CLASSIC TMGC: A, B and C are its A, B and START keys, and walking with the device
  counts steps. Thanks to Rurounik for its core.
- **ROM folders follow the main menu:** with ROM FOLDERS on AUTO, ROMs are sorted into `roms/COLOUR TMGC/<toy>/`,
  `roms/CLASSIC TMGC/` and `roms/CLASSIC DIGIMON/`. ROMs already sorted into the old folders (`roms/PS/`,
  `roms/CLASSIC/` ...) move by themselves, and the empty old folders are removed. Saves are not affected.
- **Character names:** the game list shows the pet's character name for the English Meets, On and Some (when the pet
  has no name of its own) and for the English 4U+, for example MAMETCHI.
- **SAVE & POWER OFF** in the quick menu: saves the game and switches TamaNest off.
- **Wi-Fi transfer:** drop whole folders onto the page, or use UPLOAD FOLDER; the folders are made on the SD card.
- **Unknown files** in `roms/` say UNKNOWN FILE in the list; you can still start them with START ANYWAY.

## Improvements

- **Battery life in the menus:** the speaker kept the device awake while the menus were asleep. They now sleep
  properly.
- **Pet pictures keep their clothes** and accessories in the game list and on the loading screen.
- **ROM files a little short of 8 MB** (some dumps miss the empty end) are recognised as the game they are.
- **No restart after a Wi-Fi transfer** when memory was tight but still enough.
- **Main menu:** SETTINGS, SCREENSHOTS and FILE TRANSFER now sit below the line, under the game lists.

# TamaNest 1.14.1

## Fixes

- **Games wrongly marked NOT SUPPORTED:** 1.14.0 marked some working ROMs, such as some English iD L files, as not
  supported, so they would not start. That check is switched off again, and those games start as before.

# TamaNest 1.14.0

## New

- **New game list:** every game shows its pet bigger, with three lines: the game's name, the pet's name (or when you
  last played), and the pet's age and generation with the date you last played. The classic list has the same look.
- **Food icons from your own game:** the status bars now show the food pictures and empty slots from the game you are
  playing, read from your own ROM (all the colour Tamagotchis TamaNest plays). Quick menu > SHELL > FOOD ICONS
  switches back to TamaNest's own drawings.
- **Tidier menus:** the quick menu now has PICTURE (size, LCD colours and effect, saturation, palette), SHELL (shell
  colours and pictures, text colour, status bars, clock, battery) and GAME (game speed, clock sync, tone, fast menus or
  screen off), with actions such as EZTOOLS, DLC and screenshots below them. SETTINGS has PICTURE, MENUS (theme, dark
  mode, menu bar, loading), BUTTONS, DATE/TIME and GAME LIST (ROM order, ROM folders, fast load). Settings that are
  kept for each game separately say THIS GAME at the top. AUDIO is now called TONE, and the menus have new icons.
- **LCD effect on the shell** is now a choice (PICTURE > ON THE SHELL), off by default: the pattern stays on the game
  picture only.
- **Long DLC names** slide sideways on the highlighted row and on the item page, so you can read all of them.
- **Games TamaNest cannot play** (other Tamagotchi models, or a damaged file) now say so in the list instead of
  failing to start.

## Improvements

- **English-patched Meets (Fantasy, Pastel, Sanrio, Sweets):** fixed the room turning green and the grey copies of a
  pet's ears or face. This came from the English patch itself, and TamaNest now corrects it when the game starts; your
  ROM file is not changed. If a save already shows a green room, change room once (for example go outside and back).
- **EZGROW ages:** after EZGROW the pet's age in years is right straight away, instead of jumping the next day.
- **Big patches and VDPs:** the P's with all the English patches, VDPs and lots of DLC no longer runs out of room for
  its save data. Games that take patches keep extra memory free for them, and if memory does run short, DLC now says
  NOT ENOUGH MEMORY with a tip instead of showing no files.
- **Custom shells** load again in games with very big saves.
- **Closing the quick menu** wakes the game if it switched its screen off while the menu was open.
- **Loading screen pets** have steady sizes and a steadier walking pace.
- **Meets and On** are named correctly in the list whatever the ROM file is called.
- **Classic SCREEN OFF** now waits 50 seconds by default, with more choices (30 seconds to 5 minutes).

# TamaNest 1.13.0

## New

- **Connect two TamaNests:** the games' own connection menus now work between two TamaNests, over the air, just like
  pointing two toys at each other. Play, visits, presents and the rest, for Plus Color, Hexagontchi, iD, iD Lovely
  Melody, iD L and P's. Start the connection on both, as on the real toys. Both TamaNests need version 1.13.0 or
  newer. (4U, 4U+, Meets and On all connect differently; they come later.) P's connections take a while to link for
  now; they will load faster in a future update.
- **BORDER TEXT** (quick menu > BORDER): the border clock and battery are now easy to read on dark shells. AUTO
  switches to light text on a dark shell colour or picture; DARK and LIGHT choose one yourself.
- **12 or 24 hour clock** (SETTINGS > DATE/TIME > CLOCK).

## Improvements

- **Saves with big patches and lots of DLC:** a game with a lot of changed save data (for example the Japanese P's
  with the English patches and many downloads) now goes into the fast-load store by itself, so it no longer runs short
  of memory. If a game ever does run out of room for its save data, TamaNest now stops it straight away, so only the
  last few minutes are lost instead of the whole session.
- **GAME SPEED:** above x1, TamaNest keeps saving every 5 minutes, also while the game's screen is off.
- **Waking from menu sleep:** fixed a rare freeze on the 2.16 when waking up from the menus.
- **Pets in the game list** are drawn with the same pixel grid as the menus.

# TamaNest 1.12.0

## Thank you, Rurounik

The 4U / 4U+ BUMP, Touch Spot cards and app link, and the classic EZTOOLS are **Rurounik**'s work. I brought them
into TamaNest and tested them. Thank you, Rurounik!

## New

- **BUMP for the 4U and 4U+** (quick menu > GAME > BUMP): the toy's own NFC BUMP without a second toy. Choose it on
  the home screen while your pet is awake; if a little animation is playing, TamaNest waits and tries again.
- **Touch Spot cards and app link for the 4U and 4U+:** with Rurounik's companion app on an Android phone or tablet,
  TamaNest receives Touch Spot cards and links with the app over Bluetooth.
- **Classic EZTOOLS** (quick menu > EZTOOLS): EZCARE and EZGROW for P1, P1 (Japan), P2, Angel, Morino, Umino,
  Genjintchi, Mothra, Tamaotch (EZGROW moves it on by an hour), Yasashii, Digimon V1 (English), V2, V3 and V4,
  Connection V3, Uratama, Tama-Go and Friends, plus EZGOTCHI (points) for Connection V3, Uratama, Tama-Go and Friends.
  The Santaclautchi has EZCARE.

## Improvements

- **Saves while the pet sleeps:** while the game's screen is off, TamaNest now saves every hour (every 5 minutes
  while you play). Before, a sleeping pet was sometimes saved only when you left the game.
- **P's catch game:** its occasional slow moments should be much less noticeable now, as the game no longer races
  ahead afterwards to catch up.
- **EZGROW** now also works on the Japanese P's and on more 4U+ dumps.

# TamaNest 1.11.0

## Thank you, Rurounik

EZGROW for Plus Color, iD, iD L, P's, 4U and 4U+, VIRTUAL DEKA and the Devilgotchi's EZTOOLS are **Rurounik**'s
work. I brought them into TamaNest and tested them. Thank you, Rurounik!

## New

- **EZGROW** (quick menu > EZTOOLS): your pet grows to its next stage now. TamaNest only brings the moment forward;
  the game evolves the pet itself, with its own animation. Works for Plus Color, Hexagontchi, iD, iD Lovely
  Melody, iD L (incl. 15th Anniversary and Princess Spacy), P's English, 4U, 4U+ English and Meets/On/Some. On
  Meets/On/Some, TamaNest asks the game itself whether the pet is asleep,
  and if it is, EZGROW waits for another time.
- **VIRTUAL DEKA** (quick menu > EZTOOLS): donate 1000 Gotchi Points to the Big Heart Tamagotchi for the
  Magokorotchi item. For Plus Color, Hexagontchi, iD, iD Lovely Melody and iD L (incl. 15th Anniversary and Princess
  Spacy).
- **Devilgotchi EZTOOLS:** EZCARE and EZGROW for the Devilgotchi.
- **Battery percentage while playing:** quick menu > BORDER > BATTERY: OFF, ICON or ICON+%.
- **5% steps** for SOUND and BRIGHTNESS (SOUND now goes down to 5%).
- **DARK MODE** (SETTINGS > SCREEN): dark menus, in every menu colour.
- **DLC pictures:** ADD FROM SD shows a picture of each item, and B on an item opens a page with a big picture,
  its name and what it is. The lists of installed items show pictures and names too.

## Improvements

- **Wi-Fi and MyMeets after a Meets/On game:** TamaNest now keeps more memory free, so CHECK ONLINE no longer
  restarts TamaNest after a Meets/On game, and MyMeets gifts save at full speed.
- **Meets/On "CANNOT LOAD SAVE":** when the ROM store was full, a Meets/On game could run short of memory and refuse
  its save (the save itself was never harmed). It now goes into the ROM store instead (the first start after that
  takes a little longer).
- **Walking pet:** the P's loading-screen pet no longer mixes in pictures of its earlier stages.

# TamaNest 1.10.0

## New

- **Classic pets in the menu:** CLASSIC TMGC now shows each classic's pet next to its name, like COLOUR TMGC, with
  the pet's age for most Tamagotchis and the Digimon (AGE 3). The pet is found on the toy's own dots while you play,
  so a game shows its pet after its next save. The loading screen shows it too, and SETTINGS > SCREEN > LOADING > PET
  works for the classics as well.
- **Classic families:** editions of the same classic (for example P1, P1 JAPAN and P1 EN) are grouped into one row,
  like the colour games.
- **CLOCK SYNC:** quick menu > GAME > CLOCK SYNC, for each game. ON (as before): the game's clock follows the
  device's clock. OFF: the game keeps its own time, so a time you set in the game stays.
- **English-patched Meets:** the Meets English patch now runs at full speed with fast saves, and a pet's name no longer
  shows up before its speech bubble or on top of menus.
- **FAST MENUS is faster:** the On's menus now open and scroll about as quickly as you can press, and closing a menu
  with C goes straight back to the room (the toy normally waits half a second there). Only the menus are sped up:
  the pet, walks, outings and games keep their normal speed.
- **10-icon skins:** a skin's `icons.png` can now replace the 10 icons of Connection V3 and Uratama (two rows of five,
  or one row of ten).

## Improvements

- **The COLOUR TMGC list opens quickly after a restart:** TamaNest remembers which ROMs it has already checked.
- **Meets/On animations during big saves:** to get through a big save quickly (for example hatching after a marriage
  or a MyMeets gift), TamaNest used to run the whole game faster, so an animation playing at the same time could look
  sped up. Now only the writing of the save is quicker; the pet and its animations keep their normal speed.
- **MyMeets gifts save faster when memory is short:** when Bluetooth has to borrow memory from TamaNest's fast Meets/On
  engine, a gift's save used to slow right down. In that case it is now about 3 times faster. More work on this is on
  the way, so that Bluetooth does not need to borrow at all.
- **Classic toys use a little less battery** while their screen is off. Further battery improvements are being worked
  on.

## Known issue

- **CHECK ONLINE after playing a Meets/On game** can restart TamaNest once (nothing is lost). Check again after the
  restart. A fix is being worked on.

# TamaNest 1.9.2

## Thank you, Rurounik

Much of this release is **Rurounik**'s work again: Uratama, Santaclautchi and Devilgotchi, the faster colour-game
pictures, the idea for the PIEZO sound, and the report that led to the fix for the 30-second hiccups. I brought it
into TamaNest and tested it on both boards. Thank you, Rurounik!

## New

- **Three more classic toys:** **Tamagotchi Santaclautchi**, **Tamagotchi Devilgotchi** and
  **Ura Jinsei Enjoi! Tamagotchi Plus (Uratama)**. Their clocks follow the device's clock
  like the other classics, and each has its own icons. Santaclautchi's date and time screens need a long press of C
  (about a second). The Devilgotchi runs from Rurounik's Devilgotchi file (`.tnx`), not a plain dump.
- **The CLASSIC TMGC list opens much faster:** TamaNest remembers the ROMs it has already checked.
- **No more hiccups every 30 seconds:** checking for the pet's picture now waits until the game is idle.
- **Smoother colour games:** pictures are passed on as soon as the game has finished drawing them (at most 40 a
  second), and loading screens draw faster.
- **PIEZO sound for colour games:** quick menu > GAME > AUDIO > PIEZO gives a colour game the brighter sound of a
  real toy's buzzer, like the Meets/On.
- **LCD COLOURS** is now its own setting (SETTINGS > SCREEN, or quick menu > DISPLAY), and LCD EFFECT only chooses
  the pattern (GRID, MATRIX or STRIPE). On the LCD 1.54 LCD COLOURS is off by default.
- **Shell pictures:** a picture saved as WebP with a `.png` name now gets a clear message ("SAVE IT AGAIN AS PNG"),
  and PNG pictures need less memory to load. If one still cannot load because the game leaves too little memory, the
  screen says so.

# TamaNest 1.9.1

- **Walking pet on the loading screen:** SETTINGS > SCREEN > LOADING has a third choice, PET: the game's pet walks
  along the loading bar. TamaNest collects a few pictures of the pet's own animation while you play at home and keeps
  them when the game saves. A game without a pet picture yet shows the egg. The pet learns which way to face by
  watching where it walks, so give a game a minute or two at home after updating.
- **Pets in the menus face the front or to the right**, never to the left.
- **Loading bar:** when a game loads quickly, the egg or pet now rolls smoothly to the end instead of jumping.
- **Pet names in the game list:** the English P's now shows the pet's character name, like PETITHANATCHI - AGE 0 -
  GEN 1 (read from your own ROM; babies and young forms keep just the age and generation).
- **Long lines in the game list** slide sideways on the highlighted game, so nothing is cut off. Other rows end in
  "..".
- **Games without a pet picture** show an egg in the game list.
- Pet pictures no longer pick up bits of the room around their edges, and pictures shown at their own size get the
  same LCD look as the rest.

# TamaNest 1.9.0

- **Your pets in the game list:** COLOUR TMGC shows each game's current pet next to its name, bigger rows with the
  pet's age and generation underneath (for example AGE 4 - GEN 1; the English On also shows the pet's name, like
  POMPOTCHI - AGE 1 - GEN 2). The picture is taken from the game screen while you play at home and kept when the game
  saves, so a game shows its pet after its next save. Games without a pet yet show when they were last played. The
  loading screen shows the pet under the bar.
- **Custom shells:** put any number of shell pictures (480x480 PNG or BMP) in `skins/TMGC COLOUR SHELLS/`, then in a
  colour game open quick menu > BORDER > CUSTOM SHELLS and step through them with A and B. Each game keeps its own.
  The colour list is now called SHELL COLOURS.
- **Skins for every ROM of a toy:** a skin folder named like the `roms/` folder (for example `skins/PS/`) is used by
  all ROMs of that toy.
- **Fixed (LCD 1.54):** the screen could freeze when waking TamaNest from menu sleep.

# TamaNest 1.8.3

- **Meets/On/Some locations:** two downloaded locations at a time (it was one), like the toys themselves. Also fixed:
  on the Meets and Some, adding a location changed the wrong setting in the pet's data, so the location did not show.
- **DLC folders:** subfolders always show now, also in folders with hundreds of files (before, a folder stopped
  being read after 200 entries). Big folders open faster after the first visit.
- **Homebrew classic ROMs:** any 12 KB `.bin` made for the P1 / P2 hardware is listed under CLASSIC TMGC by its file
  name and runs like a P1. Its clock is its own (it does not follow the device's clock).

# TamaNest 1.8.2

- **Classic toys:** smoother scrolling, for example the Digimon and P1 clock screens. Based on Rurounik's display
  timing, thanks Rurounik!
- **Classic toys with a skin** draw faster.

# TamaNest 1.8.1

- **Pokémon Breeder mini:** the left and middle keys are swapped. The left key is now A and the middle key is B.
  Before, carrying the egg meant holding the middle key, and on the AMOLED 2.16 holding that key switches the device
  off.
- Fixed a crash that could happen when waking TamaNest from menu sleep after playing a game.

# TamaNest 1.8.0

## Thank you, Rurounik

This release brings **Rurounik**'s Vintage Classics work into TamaNest's classic toys: two new toys, English patches
and a Digimon battle update. TamaNest has one classic engine for all of it, so your saves and settings work the same
for every toy. Thank you, Rurounik!

## New (beta)

These are new and have only had a little testing so far. Please report anything odd on GitHub or Discord.

- **Digimon D-Power (EU 1.01):** walk with the device to count steps, touch the top, bottom, left or right of the
  screen for its arrow buttons, and swipe down from the top of the screen when it asks for a card.
- **Pokémon Breeder mini (English)**, through the PokeMini emulator by JustBurn: left key = B, middle key = A, right
  key = C, and touch near an edge of the screen for the D-pad. Put the Pokémon mini BIOS (`.min`, 4 KB) in `roms/`
  as well; without it PokeMini's free BIOS is used.
- **English patches of the classic toys:** English Tamagotchi and Digimon ROMs are listed next to the originals. A file
  named like `TamagotchiP1_EN.bin` shows as EN, other patched copies as MOD. The 32 KB English Digimon patches work
  too.
- **Digimon battles:** with the English Digimon patches, an opponent from another version is drawn as it looks in its
  own version.

## Changes

- **Classic toys' fourth input** (Angel, Morino, Umino, Genjintchi and Tamaotch's shake) is now A, B and C together.
  A+B and A+C now reach the game as two buttons, as on the real toys.
- **Classic toys' quick menu** opens only when C is held on its own, so button chords never open it.
- **CLASSIC TMGC** can list up to 64 games (it stopped at 24).
- **LCD 1.54:** the low brightness settings (10% to 60%) are dimmer, for playing in the dark. Holding B to power off
  only counts when B is held on its own.

## Known issues

- **Pokémon Breeder mini:** its clock keeps its own time from the save; it is only set from TamaNest's clock when the
  game starts fresh.
- **Meets/On/Some after MyMeets (LCD 1.54):** receiving an item can still be slow, and TamaNest restarts when you leave
  the game afterwards. Your game is saved before the restart.

<br>

# TamaNest 1.7.0

## Thank you, Rurounik

A lot of this release is **Rurounik**'s work again: the Friends link, the new LCD EFFECT patterns, the safer Meets/On
start, the Wi-Fi retries and the faster screen on the LCD 1.54. I brought it into TamaNest and tested it on both
boards. Thank you, Rurounik!

## New

- **Friends link (Tamagotchi Friends):** EXCHANGE, BFF, VISIT and SPECIAL now work without a second toy. In the game's
  connection menu TamaNest shows a list instead of the radio: meet a new friend, or one you have met before (with
  their friendship level). Quick menu > GAME > BUMP LIMIT can lift the game's daily limit.
- **LCD EFFECT** replaces LCD SHADER (SETTINGS > SCREEN, or the quick menu's DISPLAY): OFF, GRID, MATRIX or STRIPE,
  each explained on screen. MATRIX (dark gaps between the pixels, like the real screens) is the new default on the
  AMOLED 2.16; if you had changed LCD SHADER before, your choice is kept. INTENSITY (1X, 2X, 3X) sets how strong the
  pattern is, and the effect now covers the shell, the status bars, the battery and the clock too.
- **Quick menu tidied up:** BRIGHTNESS, SOUND, then DISPLAY (size, LCD effect, saturation, palette, buttons),
  BORDER (shell, status bars, border clock, battery) and GAME (audio, game speed, fast menus or screen off). Each
  one only lists what the game you are playing uses. MENU BAR, LOADING and THEME are only in SETTINGS > SCREEN now.

## Improvements

- **ENHANCED sound is the new default** for every game (quick menu > GAME > AUDIO). If you had picked FILTERED
  for a game, it stays; ORIGINAL is still there if you prefer the plain buzzer.
- **Plus Color minigames** now run at the real toy's speed (they ran about twice as fast). This also applies to
  Hexagontchi.
- **Smoother screen on the AMOLED 2.16:** game pictures reach the screen about twice as fast.
- **Meets/On/Some:** a safer start (a save that cannot be loaded is left untouched and you are told), and steadier
  pictures.
- **Wi-Fi:** finding networks and connecting try again by themselves when memory is short.
- **LCD 1.54:** faster screen updates.

## Known issues

- **Meets/On/Some after MyMeets (LCD 1.54):** receiving an item can be slow again (around a minute and a half of PLEASE WAIT),
  and TamaNest restarts when you leave the game afterwards. Your game is saved before the restart. A fix is on the
  way.

## Removed

- **DISPLAY (AUTHENTIC / BALANCED / SMOOTH)** and **TIMING**: every game now uses the smooth setting, which looked
  best in every test.

<br>

# TamaNest 1.6.2

## Fixes

- **Tamagotchi P's English patches:** Mr. Blinky's English patches now install completely. Before, patches 3 and 4
  ran out of room and the game could end up broken. TamaNest now has room for 2 MB of changes
  to a game's flash memory (it was 1 MB), and only uses the memory a game actually needs. If a game ever does run out
  of room, the NOT SAVED screen now says so, and your last good save is kept.
- **Date in iD L and P's:** the date now follows TamaNest's clock for every pet. Before, it was only corrected for
  some pets, so many players saw the time update but not the date. The 4U now follows the date too.

**Patching tip:** the patches take about a minute and a half each on TamaNest. The P's holds only two destinations
at a time, so remove EP001 and EP002 in the DLC menu before adding EP003 and EP004. Patching changes your pet's
game permanently, so it is worth keeping a copy of your save first.

<br>

# TamaNest 1.6.1

## A big thank you to Rurounik

1.6.1 is a small fix on top of 1.6.0, and most of 1.6.0 is **Rurounik**'s work. They built and researched the Digimon
battles, Tama-Go figures, Friends Bump, the AUDIO modes, the classic palettes, case taps, the Connection V3 restart and
the new D-Tector inputs, and shared the ideas behind the faster Meets/On drawing. I brought their work over into
TamaNest and tested it on both boards. Thank you, Rurounik! See the 1.6.0 notes below for everything that is new.

## Fixes

- **Online updates:** CHECK ONLINE could keep downloading the update over and over, mostly on the LCD 1.54 after
  playing a few games. Fixed for future updates.

**Updating to 1.6.1 itself:** if CHECK ONLINE keeps downloading, turn TamaNest off and on again (home menu > POWER
OFF), then go straight to SETTINGS > UPDATE > CHECK ONLINE before starting a game. You can also update from the
installer page or the SD card.

<br>

# TamaNest 1.6.0

**If CHECK ONLINE keeps downloading over and over:** turn TamaNest off and on again (home menu > POWER OFF), then go
straight to SETTINGS > UPDATE > CHECK ONLINE before starting a game. You can also update from the installer page or the
SD card. This is fixed in 1.6.1.

## A big thank you to Rurounik

Most of this update is **Rurounik**'s work. They built and researched the Digimon battles, Tama-Go figures, Friends
Bump, the AUDIO modes, the classic palettes, case taps, the Connection V3 restart and the new D-Tector inputs, and
shared the ideas behind the faster Meets/On drawing. I brought their work over into TamaNest and tested it on both
boards. Thank you, Rurounik!

## New for the classic toys

- **Digimon battles.** Choose connect in your Digimon's battle menu, then tap the screen: your Digimon automatically starts a fight
  from one of your Digimon ROMs (V1-V4), run by a second copy of the emulator. Both toys play the battle out
  themselves, nothing is made up by TamaNest. The opponents are prepared in the background the first time you play
  a Digimon ROM (about a minute) and kept on the SD card.
- **Tama-Go figures.** Put your figure dumps in `dlc/TAMAGO/` (folders are fine), then quick menu > DLC in the
  Tama-Go. The figure stays on when you leave and come back, until you take it off.
- **Friends Bump.** In the Friends' Bump screen (BFF or Special), tap the screen and a pretend friend or kiosk
  answers. Visiting a friend's pet is not supported yet.
- **AUDIO** (quick menu, every game): ORIGINAL, FILTERED (a softer tone) or ENHANCED (a brighter tone), for each
  game.
- **PALETTE** (quick menu, classic toys): 22 colour sets for the LCD, or your own with CUSTOM, for each game. Palettes are most noticeable when you are not already using skins.
- **Angel, Morino, Umino:** tap the device (motion sensor) for the toy's case contact. What each game does with it
  still needs testing, so please tell us what you find.
- **D-Tector (beta):** the step counter, the light sensor and the trigger have been reworked to follow the real toy
  more closely. These changes are still untested, so the D-Tector stays in beta.

## New for Meets/On/Some

- **Locations as DLC.** Put location files in `dlc/ON/`, then quick menu > DLC > ADD FROM SD. A new location replaces
  the one already on the toy, as on the real one.
- **Fan-made items:** DLC files whose check number does not match (often fan translations) are now listed with a
  **!** and can be added anyway. Before, they were hidden.
- Faster drawing in busy scenes.

## Fixes

- **Connection V3:** RESTART ROM no longer loses your pet. The game is saved first, then the toy is reset; on the egg,
  press B and choose DOWNLOAD to bring your pet back, as on the real toy.

<br>

# TamaNest 1.5.0

## Haven't reinstalled over USB since 1.4.0?

1.4.0 changed how the device's memory is divided, and 1.5.0 needs the new layout. If you haven't reinstalled
TamaNest over USB since 1.4.0 (for example, you updated to 1.4.0 over Wi-Fi or the SD card), please reinstall once
from https://waviegotchi.github.io/TamaNest (INSTALL / UPDATE under your board, **without** selecting erase).
Settings, saves and ROMs are kept. Until then, an update to 1.5.0 over Wi-Fi or the SD card is refused and TamaNest
stays as it is.

## New classic toys

- **Tamagotchi Mini (2017)**, **Tamagotchi Connection V3**, **Tamagotchi Friends** and **Tamagotchi Tama-Go** in
  CLASSIC TMGC (no figures or connecting to other toys yet).
- **Digimon D-Tector (beta).** Walk with the device to count steps (motion sensor). Touch the left half of the screen
  for the light sensor and the right half for the trigger. Steps are confirmed working; the light sensor and trigger
  still need more testing, so please report how they behave.
- Connection V3, Tama-Go and Friends use mameise's icons from Paramix Studio.

## New

- **SCREEN OFF** for classic toys (quick menu > EXTRAS): most classic toys never switch their screen off, so TamaNest
  can do it after 1, 2 or 5 minutes without a button press (default 2 minutes, or NEVER). The game keeps running; any
  button wakes the screen without acting in the game, and the screen also wakes when the toy beeps.
- ABOUT & CREDITS has a page for the classic toys' emulators.

## Good to know

- **Battery:** the D-Tector and Tama-Go need more of the processor than the other classic toys, so they use the
  battery noticeably faster while their screen is on (the D-Tector also keeps the motion sensor on to count steps).
  The other classic toys are light on the battery. Battery improvements are planned.

<br>

# TamaNest 1.4.0

## Please reinstall once

TamaNest needs more room for the next updates, so 1.4.0 changes how the device's memory is divided. This needs **one
reinstall over USB** from the installer page, https://waviegotchi.github.io/TamaNest (INSTALL / UPDATE under your
board, **without** selecting erase). Settings, saves and ROMs are kept. Until then, TamaNest shows a reminder once
after each update.

- Until you reinstall, TamaNest keeps working, but later updates may not fit and will be refused.
- After reinstalling, each ROM takes a little longer the first time you load it, while TamaNest copies it again.

## New

- **Tamagotchi Tamaotch.** Shake the device to play with the pet (the motion sensor is only on while the game asks
  for it), or press A and C together.
- **Tamagotchi Yasashii.** Its six lamp buttons sit in the border above and below the game and light up like the
  toy's. Tap them on the touch screen, or press A to move a cursor to a button and hold A to press it. B and C are the
  toy's select and cancel. Skins can give the buttons your own pictures (`buttons.png`, see the README).
- Classic toys without a skin now have the same faint shadow under the LCD dots as with a skin.

## Fixes

- AMOLED 2.16: the gap around the game is now a very dark shade of the shell instead of black. This makes the faint
  lighter lines from its corners to the screen edge much less visible.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.3.1

## Fixes

- Meets/On/Some: CONNECTION > APP (VISIT / DOWNLOAD with MixingMeets or WebMeets) could make TamaNest switch off.
  1.3.0 left too little memory free for Bluetooth; that is fixed.
- Classic toys: Angel, Morino, Umino, Genjintchi and Mothra showed the wrong icon for some menu items (for example
  Umino's food icon opened the status screen). Each toy now shows its icons in its own order.
- The shell colour picker no longer looks frozen when the game switches its screen off while you choose (P's does
  this after about 30 seconds). The game's picture stays while you pick, for up to 5 minutes.
- MyMeets: TamaNest now shows up to the app more often while it searches, which should help the Windows app find it.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.3.0

## New

- **Classic toys.** A new CLASSIC TMGC menu for the original toys: Tamagotchi P1, P1 (Japan), P2, Angel, Morino,
  Umino, Genjintchi and Mothra, and Digimon V1 (English and Japanese), V2, V3 and V4. Put the ROM files in `roms/`
  as usual. The LCD is drawn dot by dot with icons of TamaNest's own design, the toy's clock follows the device's
  clock, and saves and daily backups work as for the colour toys. Angel, Morino, Umino and Genjintchi: press A and C
  together for the toy's fourth input.
- **Skins.** Give a game your own pictures in `skins/<game>/`: `shell.png` for the border, and for the classic toys
  `screen.png` (shown behind the LCD) and `icons.png`. TamaNest doesn't come with any skins; see the README.
- **Menu colour.** SETTINGS > SCREEN > THEME: green, mint, sea glass, blue, lavender, pastel pink, pink, berry, amber
  or grey.

## Fixes

- No more flash of the old picture when TamaNest starts.
- If a ROM can't be loaded, the screen now says why (for example file not found or not enough memory).

## Known issues

- The Meets can slow down a little in busy scenes.
- Meets/On/Some: after adding a room through DLC while it is on screen, part of the old room can stay until the
  game draws the screen again.
- Plus Color: the arcade games run a bit too fast.
- 4U and 4U+ can still lag briefly after fast button presses.
- P's: the catch game can sometimes slow down for a few seconds.

## Thanks

- A big thank you to **Rurounik**, who brought the classic toys to TamaNest, and before that designed the MyMeets
  Bluetooth bridge, ported TamaNest to the LCD 1.54 and shared many Meets/On speed-up ideas. ABOUT & CREDITS now has
  a page for them.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.2.0

## New

- **Tamagotchi Meets and Some.** The Japanese Meets (tested with Magic) and the Korean Some (tested with Fairy) now
  play, with the same features as the On. As they are new, they show a short note the first
  time you open them.
- **Status bars, EZTOOLS and DLC for the Meets/On/Some.** Hunger and happiness beside the game (hidden while
  the pet is out), EZGOTCHI / EZCARE in the quick menu, and DLC from `dlc/ON/` (food, items, accessories and rooms;
  a new room replaces the current one; tested on the On).
- **Status bars and EZTOOLS for iD, iD Lovely Melody and Hexagontchi.** The bars now also hide while the pet is out
  in these, and in iD L 15th Anniversary, Princess Spacy and 4U.
- **DLC for iD L 15th Anniversary and Princess Spacy** (from `dlc/IDL/`).
- **Shell colours** (quick menu > EXTRAS > SHELL), chosen per game: AUTO (the toy's own colour), OFF or one of 17
  colours, changing live around the game. Add your own colours with a `shells.txt` file on the SD card (see the
  README).
- **ROM folders.** ROMs can sit in folders inside `roms/`. TamaNest offers once to sort them into one folder per toy
  (SETTINGS > ROM FOLDERS: AUTO / OFF). Up to 64 ROMs.
- **SAVE CHECK.** If you replace a ROM file with a different one under the same name, TamaNest notices, reads the
  new file and asks before loading a save made with the old one.
- **Buttons on the side** for one-handed play: SETTINGS > SCREEN > BUTTONS now also has LEFT and RIGHT.
- 4U and 4U+: the happiness gauge fills with the toy's own rainbow colours.
- LCD 1.54: new colour defaults (SATURATION 100 %, LCD SHADER on) and a better colour curve on the screen.

## Fixes

- Sounds in the colour toys (iD, iD L, P's, 4U, 4U+ ...) no longer stretch or rush when the game is briefly busy,
  for example after pressing B.

## Known issues

- The Meets can slow down a little in busy scenes.
- Meets/On/Some: after adding a room through DLC while it is on screen, part of the old room can stay until the
  game draws the screen again.
- Plus Color: the arcade games run a bit too fast.
- 4U and 4U+ can still lag briefly after fast button presses.
- P's: the catch game can sometimes slow down for a few seconds.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.1.2

## New

- **Waveshare ESP32-S3-LCD-1.54 support.** TamaNest now also runs on the smaller 1.54" board. On the installer
  page, press INSTALL / UPDATE under your board. Differences on the LCD 1.54:
  - the game is drawn at 1.5 screen pixels per game pixel with softened edges (SIZE: NORMAL, LARGE, FULL);
  - type Wi-Fi passwords with the buttons, or use SET UP WITH A PHONE;
  - no clock chip of its own, so the clock stops while it is switched off: TamaNest remembers the time and asks at
    the next start whether to continue from it, set it from the internet or by hand;
  - the clock and battery sit in the screen's corners (the LCD 1.54's screen has square corners);
  - SATURATION up to 120 % (default 110 %), LCD SHADER off by default;
  - hold the middle key (PWR) for 5 seconds to save and switch off (it goes off when you let go).
- The installer checks the device before installing and warns you if you picked the other board's version.
- SETTINGS > UPDATE shows which board TamaNest was built for.
- **Tamagotchi On and Meets save much faster.** The first-start PLEASE WAIT, egg hatching and other saves now take
  a few seconds instead of over 20 (faster than the real toy).

## Fixes

- The Tamagotchi On no longer shows the "not tested yet" note when you start it.
- The installer no longer crashes Chrome when an install is stopped.
- The first notes of the Tamagotchi On / Meets start-up melody are no longer skipped.

Thanks to **Rurounik** for findings from their own LCD 1.54 port.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page. Updates only
install the version for your board.

# TamaNest 1.1.1

## Fixes

- After playing a Tamagotchi On or Meets game, Plus Color, Hexagontchi, iD and iD Lovely Melody could no longer be
  started ("CANNOT LOAD ROM") until TamaNest was restarted. Those ROMs now load in small pieces, and the On / Meets
  emulator gives back all of its memory when you leave the game.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

# TamaNest 1.1.0

## New

- **Tamagotchi On and Meets.** TamaNest now plays the On (tested with the Magic, Fairy and Wondergarden
  versions) and should play the Meets (same firmware, not tested yet). Put the ROM in `roms/` as usual. A new
  emulator core makes it run at full speed on the device, with the On's own sounds and screen.
- **MyMeets over Bluetooth** (On / Meets): when the game asks you to connect to the app, TamaNest shows up as the toy
  and MyMeets (or MixingMeets) can send Gotchi Points, items and more, just like the real toy. Bluetooth is only on
  while the game is in its app mode.
- **FAST MENUS** (On / Meets, quick menu > EXTRAS, on by default): lists in the On's menus scroll faster than on the
  real toy. Gameplay, sounds and the clock are not sped up.
- **Power saving for the On and Meets**: while the game's screen is off the device naps between short bursts of game
  time, like it already does for the colour toys.
- TamaEmu and Paramix exports (`.sav` ROM images) work in `roms/` as they are, no renaming needed.
- Tamagotchi 4U: the happiness gauge beside the game now uses the 4U's own colours.

## Fixes

- Wi-Fi could fail to start ("Wi-Fi would not start") when setting the time from the internet.
- CHECK ONLINE no longer restarts TamaNest after finding that it is already up to date.
- Sound now plays at a higher sample rate on every toy (a little crisper).

## Known issues (On / Meets)

- After receiving an item through MyMeets the game pauses on the gift screen for around 15-20 seconds while it
  saves the item.
- No custom status bars, DLC or EZTOOLS for the On and Meets yet.
- Battery life while playing the On is shorter than with the colour toys.

## Thanks

Thanks to **Rurounik** for the MyMeets Bluetooth design, the button queue idea and several Meets/On speed-up ideas,
from their port of TamaNest to the Waveshare ESP32-S3-Touch-LCD-1.54. The On / Meets core is based on the T18 core of
Paramix Studio by mameise.

<br>

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.3

- Fixed: Tamagotchi 4U could get stuck in the evening - a green block where the pet should be, a long tone, and
  the game no longer responding. TamaNest's sped-up drawing for the 4U's evening colour tint had a mistake. If this
  happened to you, quick menu > RESTART ROM brings the game back (your pet comes from the game's own last save).
- New: daily save backups. For each game, TamaNest keeps the save from the start of each day in
  `saves/backups/` (the last 7 days). To go back to one, copy it over the game's file in `saves/` (rename it to
  `<game>.sav`) with WI-FI TRANSFER or USB DRIVE.

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.2

## New

- **Wi-Fi transfer** (main menu > FILE TRANSFER > WI-FI TRANSFER): manage the SD card from any web browser on the same
  Wi-Fi - phone, tablet or computer, no app needed. Scan the QR code on TamaNest's screen (or type the address and
  code it shows), then upload ROMs, saves and DLC, download saves, exports and screenshots, make folders and delete
  files. The access code is new every time, and the page only works while that screen is open.
- **Set up Wi-Fi with your phone** (SETTINGS > UPDATE > WI-FI > SET UP WITH A PHONE): TamaNest opens its own small
  Wi-Fi network. Scan the QR code to join it, and a setup page opens where you choose your network and type the
  password on your phone, with a "show password" option.
- **Better keyboard** for typing on TamaNest's screen: SHIFT for capitals, number and symbol keys on the bottom row,
  and an eye key that shows the password so you can check for typos.
- **FILE TRANSFER** in the main menu groups USB DRIVE and WI-FI TRANSFER.

## Fixes

- Long Wi-Fi network names now wrap onto two lines instead of running off the screen.
- File names with accents or Japanese characters now work on the SD card.
- The connecting and Wi-Fi setup screens show the right title (WI-FI TRANSFER, DATE/TIME or UPDATE).

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.1

- The menus now go to sleep after 1 minute without a button press (was 3 minutes).
- Fixed: after waking from menu sleep, the menus never went to sleep again.

Update from the device (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or with the installer page.

---

# TamaNest 1.0.0

TamaNest turns the Waveshare ESP32-S3-Touch-AMOLED-2.16 into a colour Tamagotchi that plays the firmware of the toys
you own, aiming to be as close to the real thing as it can get. Built on TamaEmu by maragotchi and Paramix Studio by
mameise.

## Supported Firmwares

| Toy | Editions recognised |
|---|---|
| Tamagotchi Plus Color (2008) | Hexagontchi (2009) |
| Tamagotchi iD (2009) | Lovely Melody ver. (2010) |
| Tamagotchi iD L (2011) | 15th Anniversary ver. (2011), Princess Spacy ver. (2012) |
| Tamagotchi P's (2012) | |
| Tamagotchi 4U (2014) | |
| Tamagotchi 4U+ (2015) | |

**4U and 4U+ are playable, but need further optimisation before they are perfect** (see Known issues).

Japanese originals and English translations are both recognised. A version TamaNest has not been tested and optimised
for still runs if an emulation core supports it, but may be slow; TamaNest says so the first time. Please report it on GitHub.

## Highlights

- Full speed on Plus Color, iD, iD L and P's (4U and 4U+ playable), with real-time clock and date, sleep and wake
  like the real thing.
- Automatic saves, plus the game's own saves (items, purchases) kept; export a save as a ROM image for TamaEmu / Paramix.
- Status bars beside the game (hunger and happiness), a shell colour per toy, battery and clock.
- Quick menu while playing: brightness, sound, screen options (size, saturation, LCD look, display mode, buttons),
  extras, game speed, EZTOOLS (Gotchi Points editor, full care), DLC, save & quit, restart, export.
- DLC: install items, food, games and destinations (including English patches delivered as destinations) from the
  SD card's DLC folder, for iD, iD L, P's, 4U and 4U+.
- Install and update from the web page on a computer (Chrome or Edge) or an Android phone or tablet (Chrome).
- USB DRIVE: the SD card appears on your computer, no card reader needed.
- TamaNest Updates over Wi-Fi (SETTINGS > UPDATE > CHECK ONLINE), from the SD card, or from the web installer. A failed update rolls back.
- Battery friendly: about 0.7 % per hour while the pet sleeps; TamaNest menus sleep after 3 minutes.

## Other devices

TamaNest 1.0 runs on the Waveshare ESP32-S3-Touch-AMOLED-2.16. Interested in another ESP32-S3 device? Please open a
request (issue) on GitHub.

## Known issues

- **4U and 4U+ (playable, still being optimised):** pressing buttons quickly through menus can make the game fall briefly behind (up to about a quarter
  of a second), which stretches the button sounds.
- **iD Lovely Melody:** slows down in the rhythm arcade game.
- **English patches** may apply slowly (about 80 seconds for the 4U patch). Leave the game running until it finishes.
- **TamaNest's own status bars** (the hunger and happiness display around the game) are not available yet for iD,
  iD Lovely Melody or Hexagontchi. The games' own status screens work normally. TamaNest status bars for these firmwares is planned.

## If something goes wrong

TamaNest cannot permanently damage your device. To reinstall at any time: hold the **BOOT key** (left key when the buttons are on top) while plugging
the device into a computer or Android phone/tablet, open the installer page in Chrome (or Edge) and press INSTALL. Your SD card (ROMs and saves)
is not touched by reinstalling.

## Credits

TamaNest by WavieGotchi is free software (GPL-3.0): https://github.com/WavieGotchi/TamaNest. Emulator based on tamaemu by maragotchi and
Paramix Studio by mameise. Fonts: Press Start 2P and Silkscreen (SIL OFL). Not affiliated with or endorsed by Bandai.
