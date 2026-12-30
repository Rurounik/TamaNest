# TamaNest Link

Deploy this directory as a single Cloudflare Worker. Each route has its own
SQLite-backed Durable Object class, room namespace and rate limiter.

| WebSocket | Health check | Class | Devices |
|---|---|---|---|
| /battle | /health | BattleRoom | Digimon Color and Pendulum Color |
| /plus-color | /plus-color/health | TamagotchiPlusColor | Plus Color and Hexagontchi |
| /id | /id/health | TamagotchiId | iD, Lovely Melody and iD L editions |

Each seat sends the X-TamaNest header at upgrade. HOST sends H and a mode.
JOIN sends J, a compatible mode and the six digits. The Worker accepts two
seats per room. Never log headers, PINs or payloads. The upgrade limit per
route is 18 attempts per IP per minute at each Cloudflare location.

For /id, I is iD and V is the iD option on an iD L. These two modes can
mix. L is PLAY, F is TAKE PHOTO and M is PROPOSE. Each must match itself.
G and R are GIVE and TAKE and must be paired with each other. U messages
carry timed UART bursts. Both clients acknowledge the completed exchange
before the relay sends K. The room keeps session metadata in WebSocket
attachments and uses an alarm to expire abandoned sessions.

Use Node 24 to run `npm test`. For manual deployment, install the development
dependency with `npm install` and run `npm run deploy` in an authenticated
Cloudflare environment. Preserve the migration history. Check all three
health endpoints, then run the paired ESP32-S3 and room tests. Private ROMs
and saves belong only in local tests.
