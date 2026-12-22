# ShapoGFX on the M5Stack Chain Captain (C160)

A [ShapoGFX](https://github.com/shapoco/shapo-gfx) demo for the **M5Stack Chain
Captain** (C160): ESP32-S3, 240x240 JD9853 SPI panel (40 MHz, RGB565), no touch,
three buttons A/B/C (GPIO1/4/5), 8 MB OCT PSRAM, 16 MB flash, M5PM1 PMIC and
M5IOE1 IO expander (screen power / reset / backlight) on the internal I2C.

The board layer is adapted from `starter/m5cores3` of
[sgfx-examples](https://github.com/shapoco/sgfx-examples) (same ESP-IDF 5.5
layout: `app/` + `host/` preview + `components/board/`), with the panel pins,
input and M5GFX / M5Unified versions rewritten for Chain Captain. The sample
application draws a lit, turning cube and torus (Graphics3D) under a clock with
outlined text (Graphics2D), in strips of 20 rows pushed to the panel by SPI
DMA; the buttons are mapped as A/B = turn the camera, C = cycle the spin
speed (1x, 2.5x, stop).

- ShapoGFX is pinned to **v1.27.0** (cloned by the CI into `$SHAPOGFX_PATH`).
- M5GFX / M5Unified are pinned to **0.3.1** — the first release pair with
  `board_M5ChainCaptain` support (`Panel_JD9853`,
  `Light_M5ChainCaptain` backlight over M5IOE1 PWM channel 3, M5PM1 bring-up).
  Without M5GFX board detection `M5.Display` stays uninitialised; the Chain
  Captain bring-up also requires OCT PSRAM (`CONFIG_SPIRAM_MODE_OCT=y`).

## Cloud build (GitHub Actions)

`.github/workflows/build.yml` runs on every push and on `workflow_dispatch`:

| job | what it does | artifact |
|---|---|---|
| `firmware` | `espressif/idf:v5.5.4` container: clones shapo-gfx v1.27.0, `idf.py -DIDF_TARGET=esp32s3 build`, `idf.py merge-bin` | `firmware` → `merged.bin` (flash at 0x0), `app.bin`, `flasher_args.json`, size report |
| `preview` | `ubuntu-latest`: host preview build, renders PNG frames (`preview.sh`) | `preview` → PNG frames |

Download: `gh run download -R jszsj/shapogfx-chain-captain -n firmware`

## Flash

```sh
# from any Linux host with the Chain Captain on USB (USB-Serial/JTAG):
esptool --chip esp32s3 --port /dev/ttyACM0 write-flash 0x0 merged.bin
```

On the Cardputer Zero (`cp001`) this is the documented drill: `gzip -9` the
merged bin, scp it over the reverse tunnel, `esptool write-flash 0x0` the
image, run from a detached script so a dropped ssh does not interrupt the
erase/write. After flashing press **EN/RESET** (the S3 USB-JTAG does not
soft-reset into the app); if the port does not enumerate, hold the PM1 power
key to enter download mode.

Note: the merged image includes a partition table and an app over 0x9000, so
it overwrites the NVS area of a previously flashed firmware (the xiaozhi
build on this device, say) — its WiFi credentials are lost. Restore that
firmware with its own 5-part flashing page.

## Local use

```sh
export SHAPOGFX_PATH=/path/to/shapo-gfx   # a clone of the library
./preview.sh -t 3 out.png   # the frame at 3 seconds as a PNG, on the PC (no board)
./preview.sh -h             # options: -n, -i, -g, -a, -p, -b, -c, -s, -z, -x, -o
./build.sh                  # local firmware build (ESP-IDF 5.5.4 from $IDF_PATH)
./run.sh [PORT]             # build and flash
./monitor.sh [PORT]         # serial log: frame rate and time per frame
```

| Path | What |
|---|---|
| `app/` | The application (`setup`, `update`, `draw`); ShapoGFX and standard C++ only |
| `main/` | Entry point on the board; Wi-Fi and other board services go here |
| `host/` | Entry point of the PC preview, which writes PNG files |
| `components/board/` | M5Unified bring-up, buttons, frame loop, panel output, console lines for `app::hooks.command` |

[AGENTS.md](AGENTS.md) has the rules of the application code and the pitfalls of
the board, written for coding agents and useful to people as well.
