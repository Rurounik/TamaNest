# R90 · iD and iD L online

**Install R90 on both devices.** The /id endpoint only accepts the optimized
protocol. Each device can be on a different Wi-Fi network. ESP-NOW still
uses the original B shortcut. Digimon and Plus Color use separate routes.

## Reconnecting

R89 could pair successfully and then show SYNC ERROR before the packet
counter appeared. It assumed that the infrared connection address stayed
at 0x04. A second PLAY exchange between Princess Spacy and 15th Anniversary
used 0x0e instead. R90 reads the address from SNRM, checks the UA response
and uses that address through disconnect. The relay also checks the
address and direction of every binary frame. The optimized protocol,
room code, game animations and ESP-NOW controls are unchanged.

To test with an existing save, play twice without resetting the games.
Enter STAND BY and open a fresh online room for each visit. Use the same
device to start both transfers, then try switching sides. An online error
now includes a stage and two numbers. Record that short message on each
console, the game editions and the selected activity. Keep room codes
and Wi-Fi credentials private.

| Screen | Meaning |
|---|---|
| SYNC IR | The emulated infrared discovery failed. |
| SYNC SETUP | The local infrared setup did not complete. |
| SYNC LOCAL | The local game produced an unexpected step. |
| SYNC FRAME or EARLY | A message type or the start order was invalid. |
| SYNC INPUT | A received record failed a client check. |
| SYNC SERVER | The relay rejected a record. |
| SYNC COMMIT | The final confirmation arrived before local completion. |

The two numbers are the local infrared turn and the binary block count.
They can differ between both consoles because their clocks run independently.

## Wi-Fi and touch

Use Settings → Update → Wi-Fi. The Waveshare LCD 1.54 accepts touch for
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

To run the standalone address test on a host with a C compiler, use
the following commands at the repository root.

```sh
cc -std=c17 -O2 -DTC_HOST -DTC_IRLINK -Icomponents/tama_core -Imain tests/r90/id_address.c -o /tmp/tn-id-address
/tmp/tn-id-address
```
