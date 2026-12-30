> Archived. Install R89 on both consoles and see the [R89 guide](R89_ONLINE.md).
> The old iD L to iD L pairing in iD mode was rejected by the games.

# R88 · iD and iD L online

Install R88 on both consoles and configure Wi-Fi in Settings → Update → Wi-Fi.
Each device can use a different network. The LCD 1.54 and AMOLED 2.16 use
the same room codes. The LCD keeps the R87 memory handling for TLS.

## Pair two consoles

Open the heart menu on both consoles at 1× speed.

| Consoles | First selection | Second selection |
|---|---|---|
| Two iD, including Lovely Melody | たまごっち iD | たまごっち iD |
| iD and iD L | たまごっち iD | iD |
| Two iD L, including 15th and Princess Spacy | iD L | iD L |

For iD L mode, both players select PLAY, TAKE PHOTO or PROPOSE.
For SWAP ITEM, choose GIVE and select an item on one console and choose
TAKE on the other. Eligibility, inventory capacity and the final outcome
are decided by each game. A successful transfer can still result in a
rejected proposal. Finish any prompts in the original game.

1. At STAND BY (つうしん たいき…), hold only A for 0.8 seconds or tap the
   AMOLED screen. Do this promptly. B at the original waiting screen starts
   local ESP-NOW.
2. Choose HOST on one console. Choose JOIN on the other, enter the six
   digits including leading zeroes and select OK. A moves focus, B selects
   and C goes back. Keep the code private.
3. When both show CONNECTED, press B once on either console. The packet
   counter updates during longer transfers. C cancels the session.

If the online menu does not open, exit the screenshot toolbar, check the
speed and re-enter STAND BY. The shortcut only appears for supported peer
modes. DOWNLOAD, SPECIAL, Plus Color and Hexagontchi entries in the iD
family menus are outside this route.

CODE OR MODE can mean an expired code, a full room or incompatible options.
There are 90 seconds to join, 32 seconds to start and 150 seconds for the
exchange. Re-enter STAND BY to try again. If a connection drops during the
final confirmation, check both games before sending an item again.

## Implementation and checks

The Worker routes /id to the TamagotchiId Durable Object with a separate
room namespace and rate limiter. /battle and /plus-color keep their own
namespaces. The /id/health endpoint identifies this protocol. Each real
session sends timed infrared data, which can include the in-game name,
over a TLS WebSocket. The consoles keep the ROM, save and Wi-Fi credentials
locally. The Worker checks mode, order, frame structure and checksums.

Internet waits pause the guest clock. Each console checkpoints the emulator,
display and small overlays, then stages changed flash pages until the relay
receives both acknowledgements. An error before the local confirmation
restores that console's checkpoint. Keep backups of the microSD.

The live two-board test uses synthetic UART data and the production client.
The separate offline ESP32-S3 test runs the game core on two virtual boards
against the same room code. Private images and disposable game states are
supplied locally and are excluded from the repository and build artifacts.
