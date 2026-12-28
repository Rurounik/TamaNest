# Digimon Color component for Rurounik R45 AMOLED

This is a modified emulator port. Source changes dated 2026-12-21.

The CPU, LCD and SoC code is based on [Fakonov's GPCE4 emulator](https://github.com/Fakonov/digimon-color-emulator-for-aipassport/tree/11f9939932643ebbe78da5ef74b90465bdc2aa97), licensed under GNU GPL version 2 or later. See [COPYING](COPYING). The upstream project adapts the unSP 2.0 CPU, Generalplus GPCE4 machine and SoC, generic SPI flash and ST7735 LCDC implementations from [MAME](https://github.com/mamedev/mame). The unSP CPU sources credit Segher Boessenkool, Ryan Holtz and David Haywood. The original source headers retain their attribution.

The files under isa/ contain MAME-derived instruction decoding. The compatibility headers, st7735, gpce4 and selected unsp_glue routines come from the emulator port. This version changes two dispatch paths, the execution loop, flash access, IRQ pacing, guest sleep, note clock selection and display acceleration. It uses no precompiled cartridge blocks. The combined firmware follows the parent project's GPL version 3 terms. See [LICENSE](../../LICENSE) and [NOTICE.md](../../NOTICE.md).

The R26 DMC1 adapter adds the per-image service maps, SD loading and cache, guest-only write overlay, saved state, clock checks, C interface, AMOLED session and host tests. The three collaborations use compatibility mappings for the supplied 221017A internal ROM. Their behavior remains experimental, especially outside the routes covered by the tests. This source distribution contains no DMC cartridge or internal ROM data. Provide both files separately from your own device.

R26 DMC2 (2026-12-21) changes the numbered cartridge drawing calls and sprite operations, sector-safe graphics reads, tick wait batching, completed-band detection and the Xros Wars startup table. Its launcher uses internal AMOLED transfer buffers and the existing TamaNest piezo synthesizer. The host replay and display tests are under tests/.

R26 DMC3 (2026-12-21) adds partial wait-loop and idle audio service acceleration, event-boundary sound observation, calibrated output pitch and tile-row invalidation. The launcher provides DMC and PenC response curves and sparse panel windows. The adapter retains the existing snapshot format. The acoustic profiles contain relative harmonic levels derived from private recordings. No recordings are bundled.

R26 DMC3 PenC1 (2026-12-21) extends the existing adapter with separate 231024A validation, a Pendulum Color unSP service map, the IOA1 pendulum contact, the dual-level sound gate and the Godzilla startup table. The peripheral, sound and state tests run against user-provided images. No BIOS, game binary or sound sample is included in these sources.

R26 DigiNOW1 (2026-12-21) observes the IOB3 output gate and the native receiver state. The adapter transfers eight-word records through a separate ESP-NOW service per protocol. The guest remains responsible for constructing and processing the messages. Radio and queue state stay outside the save format. The paired replay requires separately supplied cartridges and internal ROMs.

R26 DigiNOW2 (2026-12-21) modifies the unSP indirect-load handling and the AMOLED adapter. The two verified command readers see the test jumper and USB sense inputs only at their own sample sites. The three-button decoder, timer logic, menus and evolution decisions run from the supplied cartridge. The launcher reads sprite slot 9 from the home scene with the native transparency key and ROM addressing. The pose cache is host-only. No image data or ROMs are included.

DigiNOW2.2 (2026-12-21) reserves a two-second solo C hold for the TamaNest Quick Menu. At idle with no selected icon or pending debug command, BC sends a short virtual C and reduces the active native C countdown to its last tick. The cartridge draws its own settings screen. No ROM bytes, virtual clock settings or checkpoint formats change.

DigiNOW2.3 (2026-12-21) updates the AMOLED display adapter, paused previews and host tests. The GPCE4 core, firmware inputs and ROM images are unchanged.
