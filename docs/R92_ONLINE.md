# R92 · Tamagotchi P's PLAY over Wi-Fi

AMOLED 2.16 and LCD 1.54 can share a room from different networks. Update
every participant to R92. Configure Wi-Fi in Settings → Update → Wi-Fi.
Use a different pet on each unit. Keep the room code private.

## Play

1. Open the heart menu, then TAMA P's → PLAY.
2. One player chooses INVITE, the number of **friends**, then HIDESEEK
   or COOKING. Wait for the prompt to press B. Hold **A alone for 0.8 s**
   or tap the screen to open an internet room. Share the six digits.
3. Each friend chooses GO PLAY. When the P's is waiting to connect, use
   the same shortcut. Enter the code on the keypad. A moves, B selects.
   Select OK after the sixth digit. Touch works on supported panels.
4. The counter includes the host. When full, the host presses B at
   B START. Guests wait. Keep all units powered on through SYNC.
5. The host runs the activity. On a visiting unit, AWAY is part of the
   native sequence. Wait for the pet to return.

| INVITE setting | Total devices | Guests entering the same code |
|---|---|---|
| 1 friend | 2 | 1 |
| 2 friends | 3 | 2 |
| 3 friends | 4 | 3 |

For local play, use the original B prompt without the online shortcut.
ESP-NOW still pairs two devices. The P's shortcut is specific to the two
PLAY activities. Other P's menus and accessories keep their existing behavior.

## Recovery

C cancels. The room expires after 120 seconds waiting for people, 45 seconds
waiting for B, or 180 seconds during transfer. If a peer leaves before
confirmation, start a new invitation. CHECK PET IDS means the host received
a duplicate or invalid identity. Use distinct pets. For an error report,
include the full message, panel, game, room size and role. Omit room codes,
saves, device identifiers and Wi-Fi credentials.

Use the application-only update on an existing compatible installation.
For local builds from the source tree, run `FAST_UPDATE.cmd` on AMOLED or
`FAST_UPDATE_LCD.cmd` on LCD. Flashing a merged image at zero can erase NVS.

## Implementation and validation

The P's UART is separate from the iD and iD L protocol. The game chooses
the roles and number of guests. Each guest performs its own discovery scan.
The host allocates separate reply slots even if guests choose the same
infrared slot. It waits three virtual milliseconds for the UART to turn
around. The ROMs still generate their file data, check the incoming
transfer and generate the final records. Data travels in groups of up to
four 476-byte parts. Network waits consume no guest time.

The emulator, display, overlays and flash pages are checkpointed until
the relay confirms all seats. A link failure before receipt of that
confirmation restores the local snapshot. A network failure during the
last delivery can leave different peers with different outcomes.

Run `node --test online/cloudflare/room.test.mjs` for the relay. The
R92 workflow checks the live service with synthetic messages and builds
a blank ESP32-S3 fixture. For private cartridge testing, put the Espressif
QEMU binary on PATH and run `node tests/r92/cartridge/run.mjs` with the
blank image followed by 2–4 pairs of ROM and matching test snapshot paths,
host first. The snapshot format is specific to this harness. It includes
the fields from `tests/r86/cartridge/main/state.h`, GRAM, overlays and
allocated spare pages. The harness uses the actual room class locally
and temporary flash copies. Never commit ROMs or snapshots.
