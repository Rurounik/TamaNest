# TamaNest Link

Deploy only this directory on Workers Free. The room class uses a SQLite-backed
namespace with the WebSocket Hibernation API. There is no account secret to set.
Each seat sends the command in the X-TamaNest header on the /battle upgrade.
The host sends HD or HP. A guest uses JD or JP followed by the six digits.
Control messages are R, B, S, W, A, K and X. Each of four F messages carries
one native 16-byte contact record in lowercase hex. The header, room PIN and
records are never printed by the Worker. The rate limit is 18 upgrades per IP
per minute at each Cloudflare location.

Use Node 24 to run `npm test`. Install the development dependency with
`npm install`, then run `npm run deploy` from this directory in a signed-in
Cloudflare environment. Confirm the /health response and run the R85 live
WebSocket and ESP32-S3 tests before rolling out firmware.
