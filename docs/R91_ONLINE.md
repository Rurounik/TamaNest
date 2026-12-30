# R91 · AMOLED connections before the room code

Update the AMOLED 2.16 first. An LCD 1.54 with R90 can stay on R90. The
optimized iD and iD L protocol, Plus Color relay and local ESP-NOW
controls are unchanged. Use the existing [pairing instructions](R90_ONLINE.md)
for iD and iD L. R91 keeps the R90 fix for repeat visits.

Use `FAST_UPDATE.cmd` with the R91 sources for AMOLED. The LCD equivalent
is `FAST_UPDATE_LCD.cmd`. Both target the active application on an existing
Wavie installation. A merged image written at address zero can overwrite
Wi-Fi settings. Leave the board connected until the update finishes.

## What changed

R90 applied the memory handoff only on LCD. Both panels now park the
guest and move its live state into PSRAM before starting Wi-Fi for
Plus Color, Hexagontchi, iD and iD L rooms. The transfer happens only
after presentation has stopped and the save buffer is available. The
interpreter's instruction window and date pointer move with it. The
station returns the internal allocation after disconnect when a contiguous
block is available. Otherwise, the game can keep running in PSRAM.

AMOLED now uses software SHA like LCD. TLS still verifies the certificate
chain and hostname. A PSA memory error during the initial connection can
trigger one new attempt after the previous transport closes. A certificate
error, HTTP response or started activity cannot trigger that retry.
Keep the six-digit room code and Wi-Fi credentials private.

## Check on hardware

1. Open the same activity on both devices and wait for STAND BY.
2. Hold A for 0.8 seconds or tap the screen. Choose HOST on AMOLED.
3. Use JOIN on the LCD and enter the six digits shown on AMOLED.
4. When both show CONNECTED, press B on just one device.
5. After the visit, create a fresh room with the roles reversed.

If the session fails, record the panel, revision, activity, HOST or
JOIN and exact message. `WI-FI START` indicates station initialization.
`TLS LOW RAM 008D` indicates a memory error while opening the secure
connection. `CERT` identifies certificate validation. `SYNC` refers to a
later stage in the activity.

## Verification

The live two-S3 test checks the internal memory gain on each virtual
client, opens real TLS connections to the relay and uses synthetic game
messages. The offline cartridge fixtures use a separate local room and
check the guest before and after the memory transfer. The public test
images contain no private cartridges or saves. These checks still need
confirmation with a physical AMOLED and its Wi-Fi radio.
