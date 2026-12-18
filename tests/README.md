# Host regression checks (R45)
These tests require Python 3, GCC and compatible ROM files supplied by the user. They use temporary directories, do not include ROMs or saves, and are not hardware/ESP-IDF compilation tests.

```bash
python tests/run_4u_r45_heap.py /path/to/4u-jp /path/to/4u-English /path/to/4u-plus
python tests/run_r45_classic_workspace.py /path/to/v3 /path/to/uratama
```

The first runs the actual public BLE source with mocked ESP/NimBLE APIs and native profile checks. The second exercises state allocation, release, fallback and EEPROM reset. For the optional state fingerprint comparison, append a path to your extracted private R44 cumulative source archive. No emulator state or ROM is written to disk.
