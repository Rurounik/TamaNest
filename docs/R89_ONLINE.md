# R89 · iD and iD L online

**Install R89 on both devices.** The /id endpoint only accepts the optimized
protocol. Each device can be on a different Wi-Fi network. ESP-NOW still
uses the original B shortcut. Digimon and Plus Color use separate routes.

## Wi-Fi and touch

Use Settings → Update → Wi-Fi. The Waveshare LCD 1.54 now accepts touch for
the network name and password in all four orientations. Move your finger
to highlight a key and lift it to type. Use the eye key to check a password.
A moves focus, B enters a key and C deletes or returns from an empty field.
The Wi-Fi keyboard releases the touch controller on OK and on back.

## Pairing

Open the heart menu at 1× on both consoles.

| First device | Second device | First menu | Second menu |
|---|---|---|---|
| iD or Lovely Melody | iD or Lovely Melody | たまごっち iD | たまごっち iD |
| iD or Lovely Melody | any supported iD L | たまごっち iD | iD |
| any supported iD L | any supported iD L | iD L | iD L |

This includes the Japanese and English iD L, 15th Anniversary and Princess
Spacy editions. Two iD L games must both select **iD L**. Selecting iD on
both can complete the infrared exchange while the games report FAILED.

For iD L, choose the same activity on both consoles (PLAY, TAKE PHOTO or
PROPOSE). For SWAP ITEM use GIVE and TAKE, selecting the item before
entering the room. The game decides eligibility, space and outcomes.

1. At STAND BY, promptly hold only A for 0.8 seconds. You can also tap
   the screen. A direct B here starts the local link.
2. Choose HOST on one console and JOIN on the other. Enter the six digits
   including leading zeroes and select OK. Keep the code private.
3. Once both show CONNECTED, press B on one device. PACKETS counts data
   messages exchanged with the relay. The screen updates periodically.
   Let the original animations finish and answer any in-game prompts.

C cancels. If a connection drops just as the final confirmation arrives,
check both games before resending an item. CODE OR MODE can indicate a
different activity, a full room or an expired code. The host waits up to
90 seconds for JOIN, then 32 seconds for B. The transfer limit is 150
seconds. DOWNLOAD, SPECIAL and the older Plus Color modes remain outside
the iD family room.

## Transport

The two clients exchange four discovery records. Each client then handles
IrLAP timing, the standard connection setup and OBEX flow control locally.
Native metadata, object data, end replies and disconnect travel between
peers. Binary frames use a block index, explicit lengths and frame checks.
Only the final confirmation after both acknowledgements allows a client
to commit staged pages. A failed exchange restores the local checkpoint.

On a local two-guest ESP32-S3 test with private game images, PLAY used
24 data messages (previously 156) and TAKE PHOTO used 26 (previously 194).
These counts exclude control messages for room setup and confirmation.
Physical transfer times depend on guest execution and network latency.

## Checks

Run `node --test online/cloudflare/room.test.mjs` and
`python3 tests/r89/keyboard.py` from the project root. The paired network
test in GitHub Actions uses simulated UART traffic and actual IDF TLS
clients. Private game images stay in the separate offline QEMU run.
