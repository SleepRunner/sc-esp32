# SC Companion for LilyGO T-Display-S3

**English** · [Русский](README.ru.md)

![Screens: ship, systems, character, location](docs/screens-en.png)

A small screen next to your monitor that shows the state of your ship and character in Star Citizen. The device reads the data straight from the game over your home Wi-Fi. No extra program runs on the PC.

This is an unofficial fan project, not endorsed or supported by RSI or Cloud Imperium Games. The device only reads data: it sends no commands to the game and passes telemetry to no one.

| Screen | What it shows |
|---|---|
| Ship | hull, shields, hydrogen, quantum fuel, speed, altitude, landing gear, boost, G-force, weapons |
| Systems | shield faces, 10 warning lamps, quantum travel, doors, lights, power |
| Character | health, oxygen, thirst, hunger, heart rate, temperature, air, gravity, pressure |
| Location | place, jurisdiction, armistice zone, balance, CrimeStat |

The interface is in English or Russian. You choose the language when you first turn the device on.

## Project status

The firmware builds, and its logic and screens are tested on a PC against a mock game. **It has not been tested on the board or with the real game yet.** Still to be checked on the device: the screen and buttons, Wi-Fi and the setup page, the connection to the real game, and long runs.

## 1. Turn on telemetry in the game

1. Add this line to `user.cfg` in the game folder, for example `StarCitizen\LIVE\user.cfg`:

   ```
   server.game.telemetry.enabled = 1
   ```

2. In the game, open **Options > Comms, FOIP, VR & Head Tracking**. Set **Local Services Access** to allow other computers.
3. Copy the telemetry passphrase from the same page.
4. Find the IP address of the PC: run `ipconfig` and look for "IPv4 Address". It is best to reserve this address for the PC in your router.

If the device cannot connect, allow incoming connections on port 2942. Run this in PowerShell as administrator, with the address of your device:

```powershell
New-NetFirewallRule -DisplayName "SC Companion" -Direction Inbound -Protocol TCP -LocalPort 2942 -RemoteAddress 192.168.1.50 -Action Allow
```

**The passphrase and telemetry cross the network unencrypted.** The game's API works that way. Use only a network you trust.

## 2. Install the firmware

You do not need to build anything. **[Download sc-companion.bin](https://github.com/SleepRunner/sc-esp32/raw/main/release/sc-companion.bin)** and write it to the board from the browser:

1. Connect the board to the PC with a USB data cable.
2. Open [Espressif's web flasher](https://espressif.github.io/esptool-js/) in Chrome or Edge on a PC.
3. Under **Program**, press **Connect** and choose the board's port, for example "USB JTAG/serial debug unit".
4. Set **Flash Address** to `0x0`, choose the downloaded `sc-companion.bin`, and press **Program**.
5. When it finishes, press RST on the board.

If the board is not in the list or does not connect, hold BOOT, press RST, release BOOT, and try again.

Installing or updating this way erases the saved settings, so you will set up the device again.

**Or from the command line**, with Python installed. Replace `COM5` with the board's port (in Linux, usually `/dev/ttyACM0`):

```sh
python -m pip install esptool
python -m esptool --chip esp32s3 -p COM5 write_flash 0x0 sc-companion.bin
```

The [checksum](release/sc-companion.bin.sha256) of the image is next to it in [release/](release/). To build the firmware yourself, see [Development](#development).

## 3. Set up the device

1. On the first start, choose the language with a button. If you picked the wrong one, press any button on the next screen to switch.
2. Scan the QR code with your phone, or join the `SC-Companion-XXXX` network with the password on the screen.
3. The setup page should open by itself. If it does not, open `http://192.168.4.1`.
4. Enter the name and password of your home Wi-Fi (2.4 GHz only), the IP address of the PC, and the telemetry passphrase. Press **Save**.

## Buttons

| Action | Result |
|---|---|
| Press IO14 | next screen |
| Press BOOT | previous screen |
| Hold both for 3 seconds | open or leave the setup |

## Messages

| Message | What to do |
|---|---|
| NO WI-FI | check the network name and password; the network must be 2.4 GHz |
| GAME OFFLINE | start the game; check the IP address, Local Services Access and the firewall |
| WRONG PASSPHRASE | copy the passphrase from the game again and open the setup |
| WAITING FOR PLAYER | the connection works; load into the game world |
| NOT AT CONTROLS | take a pilot seat |
| STALE | the game has sent no new data for 5 seconds |

## Development

Building the firmware needs Docker. The first build downloads the ESP-IDF image, which is several gigabytes.

```sh
tools/idf.sh build       # build only
tools/release.sh         # build and refresh the image in release/
```

To flash from Linux and keep the saved settings:

```sh
IDF_DOCKER_ARGS="--device=/dev/ttyACM0 --group-add $(stat -c %g /dev/ttyACM0)" tools/idf.sh -p /dev/ttyACM0 flash
```

In WSL2, first pass the board through from Windows: `usbipd bind --busid <ID>`, then `usbipd attach --wsl --busid <ID>`.

Tests on a PC:

```sh
firmware/host/get_deps.sh                       # once: libraries and tools
export PATH="$PWD/tools/.venv/bin:$PATH"
cmake -G Ninja -B firmware/host/build -S firmware/host -DPython3_EXECUTABLE="$PWD/tools/.venv/bin/python"
cmake --build firmware/host/build
ctest --test-dir firmware/host/build -j4 --output-on-failure
```

The tests draw every screen in both languages into `firmware/host/build/shots/`.

A mock game for work without Star Citizen, with the passphrase `test`:

```sh
tools/.venv/bin/python tools/mock-game/mock_game.py --scenario tour
```

To check the connection to the real game without the board, run the firmware's own connection code on a PC for 30 seconds:

```sh
firmware/host/build/link_probe 192.168.1.20 2942 "telemetry passphrase" 30
```

## Licences

- The `.proto` files in `firmware/components/core/proto`: © Cloud Imperium Games, [Star Citizen Developer Terms](firmware/components/core/proto/LicenseRef-StarCitizen-Developer-Terms.txt). They allow only free, non-commercial projects for Star Citizen.
- The Roboto Condensed font: [OFL 1.1](firmware/components/ui/fonts/OFL.txt).
- nanopb: [zlib](firmware/components/nanopb/LICENSE.txt).
- Everything inside the ready-made image: [THIRD-PARTY-LICENSES.txt](release/THIRD-PARTY-LICENSES.txt).
