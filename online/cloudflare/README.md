# TamaNest Link

Deploy this directory as a single Cloudflare Worker. Each route has its own
SQLite-backed Durable Object class, room namespace and rate limiter.

| WebSocket | Health check | Class | Devices |
|---|---|---|---|
| /battle | /health | BattleRoom | Digimon Color and Pendulum Color |
| /plus-color | /plus-color/health | TamagotchiPlusColor | Plus Color and Hexagontchi |
| /id | /id/health | TamagotchiId | iD, Lovely Melody and iD L editions |
| /ps | /ps/health | TamagotchiPs | P's PLAY, 2–4 devices |

Each seat sends the X-TamaNest header at upgrade. HOST sends H and a mode.
JOIN sends J, a compatible mode and the six digits. For /id only, prefix
these commands with 9 (e.g. 9HL). Earlier iD clients cannot join. The
P's route allows 24 upgrades per IP per minute at each location. The other
routes allow 18. Keep codes,
headers and payloads out of logs.

For /ps, PH2, PH3 and PH4 create rooms of the indicated total capacity.
PJW followed by six digits joins. The lobby message L carries the seat,
current count and total as three digits. Host seat zero starts a full
lobby with B. S carries the assigned seat and total. Each binary frame
has a kind, seat, part index and final flag (one byte each). D carries
a guest identity, I the invitation, U a guest upload, V the group data
and Z an individual finish. U and V carry up to four 476-byte parts.
The relay accepts A only after that participant's finish and sends K
after all acknowledgements. X cancels the whole session. The Durable
Object stores counts, offsets and expiry in socket attachments. It never
writes payloads or PINs to storage.

For /id, I is iD and V is the iD option on an iD L. Allow II, IV and VI.
Both iD L games must select iD L to play together. L is PLAY, F is TAKE
PHOTO and M is PROPOSE. Each must match itself. G and R are GIVE and TAKE
and must be paired with each other.

After B, the relay assigns s and w to the two clients. Only the four
native discovery messages use timed U records. Binary messages start
with 0x89 and a zero-based block index, then one or more frames, each
prefixed by its two-byte big-endian length. They are bounded at 3584
bytes and cannot cross a change of direction. The relay checks length,
IrLAP FCS, turn, and OBEX object order. Starting with R90, it reads
the assigned IrLAP address from the last SNRM frame in the third record
and verifies the fourth record (UA). Binary command frames use the same
address with bit 0 set, and responses clear that bit. This value is local
to a single room and can change on every new connection. Both clients
must reply A after disconnect before the relay sends K. Only session
metadata survives hibernation. Abandoned rooms expire via alarm.

Use Node 24 to run `npm test`. For manual deployment, install the development
dependency with `npm install` and run `npm run deploy` in an authenticated
Cloudflare environment. Preserve the migration history. Check all four
health endpoints, then run the paired ESP32-S3 and room tests. Private ROMs
and saves belong only in local tests.
