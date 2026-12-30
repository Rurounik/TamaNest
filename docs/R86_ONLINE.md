# R86 · Plus Color and Hexagontchi online

Use R86 on both consoles. Set up Wi-Fi in TamaNest before starting the game.
Each console may use a different network. Local ESP-NOW still works without
a router and uses the original connection sequence.

1. Open the cartridge's usual connection menu on both consoles. If one is
   a Hexagontchi, choose the matching entry from the table below.
2. At STAND BY, touch the screen or hold A alone for 0.8 seconds. Do this
   promptly at normal game speed, before starting the local transfer.
3. Select HOST on one console and JOIN on the other. Enter the six digits
   including any leading zeroes. A moves focus, B selects, C goes back.
4. After both show CONNECTED, press B on either console. Let the original
   games resolve the visit. C cancels the online session.

| First toy | Second toy | Hexagontchi menu |
|---|---|---|
| Plus Color | Plus Color | No extra selection |
| Plus Color | Hexagontchi | TMGC+COLOR |
| Hexagontchi | Plus Color | TMGC+COLOR |
| Hexagontchi | Hexagontchi | HEXAGONTCHI on both |

The Plus Color profile covers the original and translated builds identified
by the firmware. iD and iD Station use different hardware. Gameplay rules,
available activities, and age restrictions come from the two cartridges.

## Troubleshooting

- If the shortcut does not open, close the screenshot bar, return to 1× and
  enter STAND BY again. Pressing B in the cartridge starts the local link.
- CODE OR MODE means the code expired, the room is full or the selections
  do not match. A room waits up to 90 seconds for JOIN, then 32 seconds for B.
- A cancelled or failed exchange restores that console's pre-link state.
  Re-enter STAND BY if needed. If the connection drops just as the final
  confirmation arrives, check both consoles before retrying.
- Do not share a live code publicly. The relay handles two sockets per room.
  Treat the six digits as a temporary invitation.

## Transport and verification

The same Cloudflare Worker routes /battle to BattleRoom and /plus-color to
TamagotchiPlusColor, with independent room names and rate limits. A device
opens one TLS WebSocket. No ROM, save file or Wi-Fi credentials are uploaded.
Only native link data (which may include the in-game name) and timing travel
between peers. The relay validates the mode, turn, packet checksum and two
end acknowledgements. It keeps session metadata and does not archive payloads.

Each guest pauses while waiting for network input. The sender measures the
guest LED edges. The receiver reconstructs the packet at the guest clock,
including propagation delay. A native repeated call is permitted for a peer
that is just waking. The regular local driver resumes when the menu closes.

Run the room checks with `node --test online/cloudflare/room.test.mjs`.
The offline S3 fixture in tests/r86/cartridge ships with empty input slots.
Use two private 4 MiB cartridges and disposable standby states. State files
are a test-only little-endian stream of R86P, fields listed in state.h,
32 KiB GRAM, eight 8 KiB overlay sectors and END!. No save pointers.
The offline runner uses the production room class in a local socket harness.
Separate live tests use nonpersonal fixtures over TLS.
