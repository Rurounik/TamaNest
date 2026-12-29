# R77 · Digivice Color Evolution

Test firmware for AMOLED216 and LCD154. Apply the incremental package to R76.
The production release and both 3 MiB app slots stay unchanged.

## Controls

A goes back and B confirms on 25th, D-3 and D-Ark. Hold C first, then press
A for Next or B for Previous. Release all keys before the next command.
Touch left/right for Back/OK and top/bottom for Previous/Next. On 25th
and D-3, the direction is latched immediately until release. Only D-Ark
needs to distinguish a tap from Card Slash. Hold C for two seconds for
the Nest menu. A short C retains the device-specific Power action.

## Changes in the core

- On 25th, handle the shorter transform frame and advance the live animation
  descriptor. Keep scratch words, bank selection and the guest cursor intact.
- Batch two forward list copies on each device. Check program fingerprints
  and bound the work by the remaining instruction slots. Handle aliases
  in forward order and leave unsupported inputs to the interpreter.
- Combine common call, stack, index and far-pointer operations. Defer recording
  one-shot display calls until repeated. Reuse the second verified transform
  calculation during recording with its own return PC and stack dependencies.
- Read at most one 8 KiB page per measured period during a verified ROM wait.
  Hints follow the typical boot, menu and evolution working sets. Only use
  vacant slots, account for DAC deadlines and stop on an optional read error.
  Normal reads continue through the cartridge bank and sector overlay.
  The USB line `SD ahead` reports completed speculative reads and peak time.
  The page read counter tracks synchronous demand reads separately.
- Preserve the native 4 kHz clock, frame periods, audio settings, save layout,
  communications and the R76 display modes. No extra frames are counted.

## Reproducing the load test

Use Linux, g++ and your own cartridge image. Run the R77 script against each
project directory from the same host. The final number sets the modeled
storage delay per page in microseconds. Omit it for the CPU-only test.

```sh
python3 R77/tests/digivice_r75_load.py R76 "$ROM" 2200 evolution 6500
python3 R77/tests/digivice_r75_load.py R77 "$ROM" 2200 evolution 6500
python3 R77/tests/digivice_r75_load.py R77 "$ROM" -1 evolution
```

The fixed-slice test compares the cumulative picture and PCM hashes plus
the final save against R76. The load test uses the same input script and
a synthetic cost of 2,200 ns per weighted interpreter dispatch. Wall time
in this model includes storage reads, even during spare time. The physical
board will have different CPU, memory and card timings.

| Scripted section | Gaps | R76 → R77 FPS | Gaps above 55 ms | R77 max gap |
| --- | ---: | ---: | ---: | ---: |
| 25th menu | 209 | 19.77 → 20.07 | 11 → 3 | 72 ms |
| 25th evolution | 441 | 19.35 → 19.99 | 64 → 9 | 107 ms |
| D-3 menu | 162 | 19.77 → 19.85 | 28 → 2 | 110 ms |
| D-3 evolution | 794 | 19.91 → 19.97 | 54 → 2 | 100.3 ms |

These are simulations on 25th White and D-3 Paildramon. The page list was
profiled on these routes. Other sequences, restores and cards can differ.
Averages around 20 FPS still include isolated transitions over 100 ms.
For a device measurement, start `tests/DIGIVICE_USB.cmd` and press D on the PC
at each end of the scene. Open the Nest menu right afterwards. Compare ROM
cadence, slow intervals, longest gap and DAC counters separately from panel updates.
