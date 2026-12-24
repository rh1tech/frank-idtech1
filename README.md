<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# FRANK idTech1

Port of idTech1 games (Doom, Heretic, Hexen, Strife) for Raspberry Pi Pico 2 (RP2350) with HDMI, VGA or composite output, SD card, PS/2 or USB keyboard/mouse, and OPL music.

All four game engines are compiled into a single firmware binary. At startup, a welcome screen (IDTECH1 lettered as the DOOM logo, over Mars in a sandstorm), then a 640x480 WAD list: the WADs found on the SD card, each with its own title screen (read from the WAD), its facts and a description. Settings (F12, or the pad's Back) and a menu over the paused game are in the same look.

## Screenshots

| Welcome screen | WAD selector | Paused game |
|:---:|:---:|:---:|
| ![Welcome screen](screenshots/welcome.png) | ![WAD selector](screenshots/wads.png) | ![Paused game](screenshots/paused.png) |
| **Doom II** | **Heretic** | **Hexen** |
| ![Doom II](screenshots/doom.png) | ![Heretic](screenshots/heretic.png) | ![Hexen](screenshots/hexen.png) |
| **Strife** | **CRT effect (scanlines)** | **Settings: Picture** |
| ![Strife](screenshots/strife.png) | ![CRT effect](screenshots/crt.png) | ![Settings: Picture](screenshots/settings.png) |
| **Settings: Gamepad** | **Settings: System** | |
| ![Settings: Gamepad](screenshots/settings_gamepad.png) | ![Settings: System](screenshots/settings_system.png) | |

Captured from the HDMI output of a FRANK PGA rev B (v3.00).

## Supported Games

| Engine | Supported WADs |
|--------|---------------|
| **Doom** | doom.wad, doom2.wad, doom1.wad (shareware), plutonia.wad, tnt.wad |
| **Heretic** | heretic.wad, heretic1.wad (shareware) |
| **Hexen** | hexen.wad, hexdd.wad (Deathkings) |
| **Strife** | strife1.wad, strife0.wad (demo) |

## Supported Boards

The firmware is built on [frank-sdk](https://github.com/rh1tech/frank-sdk), and runs on every board it supports that has a picture output:

| ID | Board | Video | Sound | Keyboard / mouse / pad |
|----|-------|-------|-------|------------------------|
| M1 | Murmulator 1.x pinout (FRANK M1, M1P2) | HDMI (PIO), VGA (PIO) | I2S DAC, PWM, HDMI | USB, PS/2 |
| M2 | [FRANK](https://rh1.tech/projects/frank?area=about) M2 / [Murmulator](https://murmulator.ru) 2.0 pinout | HDMI, VGA (HSTX or PIO), composite | I2S DAC, PWM, HDMI | USB, PS/2, NES/SNES |
| NA | FRANK Next rev A (1.xx) | HDMI | TLV320 codec, HDMI | USB (on-board hub) |
| NB | FRANK Next rev B (2.xx), not tested | HDMI | TLV320 codec, HDMI | USB (on-board hub) |
| FZ | FRANK Z0 | HDMI | TLV320 codec (speaker or jack), PCM5122 HAT, HDMI | USB (PIO-USB) |
| FN | FRANK Nano | HDMI | HDMI | USB (PIO-USB) |
| Z0 | [Waveshare RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm) | HDMI (PIO) | I2S DAC module, PCM5122 HAT, PWM, HDMI | USB (PIO-USB socket), PS/2, NES/SNES |
| OP | [Olimex PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/PICO-PC/) with a Pico 2 | HDMI, VGA (HSTX or PIO) | PWM, HDMI | USB, PS/2, NES/SNES |
| TW | [UKTailwind Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3) | HDMI | PCM5102A, HDMI | USB (on-board hub), PS/2 |
| AF | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) | HDMI | TLV320 codec, HDMI | USB (PIO-USB) |
| OL | [Olimex RP2350pc](https://www.olimex.com/Products/RaspberryPi/PICO/RP2350pc/) | HDMI | ES8311 codec, HDMI | USB (on-board hub) |
| PB | FRANK PGA rev B (2.00): a PGA2350 on the M2 pinout | one-pin composite (NTSC); HDMI and VGA as M2 | I2S DAC | USB, PS/2 |

The pins of each board are in frank-sdk's board pages: [docs/boards](https://github.com/rh1tech/frank-sdk/tree/main/docs/boards).

The Core 2 (C2) is an experimental board and is not supported.

## Features

- Single firmware binary with all four id Tech 1 engines
- 640x480 menus: the welcome screen, the WAD list with each WAD's title screen, Settings, and a menu over the paused game (Resume, Settings, Quit); a WAD can be set to start at boot
- 640x480 HDMI (with **HDMI audio**), plain DVI for older monitors, VGA or PAL/NTSC composite output (320x240 picture, line-doubled)
- Sound through HDMI, an I2S DAC, PWM, the board's codec (speaker or headphone jack) or a PCM5122 DAC HAT, switchable in the settings while a game runs
- Full OPL2 music emulation (EMU8950 with ARM assembly optimizations)
- 8MB QSPI PSRAM support for game data
- SD card support for WAD files and savegames
- PS/2 and USB keyboard and mouse input (USB host on the native USB port, on a PIO-USB socket or through the board's USB hub)
- USB gamepads: XInput (Xbox 360/One, F710 in X mode), DualShock 4, DualSense, F710 in D mode, common clones and generic HID pads; analog move, turn and look
- NES/SNES pads on the joystick ports
- Keyboard layouts: US, UK, German, French
- F12 (or the pad's Back or Home) opens the menu over the game; Settings has the picture, sound, controls, gamepad, key bindings, mouse buttons and clocks
- CRT effect on the game (scanlines or an aperture grille, every colour kept) on the HSTX HDMI boards (M2, OP, NA, NB, FZ, FN, OL)
- Board settings in `frank-idtech1.ini` on the SD card; a clock that fails to start reverts to the build's by itself
- Flicker-free screens: double-buffered, flipped and palette-loaded at vertical blank

## Hardware Requirements

- One of the boards above, or a Raspberry Pi Pico 2 (RP2350) wired as one of them
- **8MB QSPI PSRAM** (mandatory!)
- **SD card**
- **PS/2 or USB keyboard and mouse**, or a gamepad

### PSRAM Options

FRANK idTech1 requires 8MB PSRAM to run. You can obtain PSRAM-equipped hardware in several ways:

1. **Solder a PSRAM chip** on top of the Flash chip on a Pico 2 clone (SOP-8 flash chips are only available on clones, not the original Pico 2)
2. **Build a [Nyx 2](https://rh1.tech/projects/nyx?area=nyx2)** -- a DIY RP2350 board with integrated PSRAM
3. **Purchase a [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107)** -- a ready-made Pico 2 with 8MB PSRAM
4. **Use a board with PSRAM on it**: FRANK Next, Z0 and Nano, Waveshare RP2350-PiZero, Pico Computer 3, Fruit Jam, Olimex RP2350pc

On M1 and M2 the PSRAM chip-select pin is found from the chip package: GPIO47 on an RP2350B, GPIO19 (M1) or GPIO8 (M2) on an RP2350A.

## Firmware Files

Each release has one UF2 per board and video output:

`<board>_frank-idtech1_<version>.uf2` for HDMI, every board's default, for example `m2_frank-idtech1_3_01.uf2`; `<board>_frank-idtech1-<output>_<version>.uf2` for the others, for example `m2_frank-idtech1-vga_3_01.uf2`.

| Output | Meaning |
|--------|---------|
| (none) | HDMI: plain DVI, for every monitor, while the sound is on the board's DAC, PWM or codec (the default, the launcher included); HDMI with HDMI audio once Settings > Sound > Output is HDMI. Del at power-on goes back to DVI |
| `vga` | VGA through the HSTX block (M2, OP): the sharper picture |
| `vgapio` | VGA through PIO (M1, M2, OP) |
| `composite` | PAL/NTSC composite (M2), 504 MHz only |
| `cvbs` | NTSC colour composite from one pin (PB, GPIO30), at 501 MHz (`-DIDTECH_CVBS_MHZ=315` for the exact colour carrier, or 444); the menus are halved to its 320x240 |

Every image runs at 504 / 126 / 126 MHz (CPU / PSRAM / flash) by default, set in Settings > System; a board that cannot start at them comes back at 252 / 66 / 66 by itself.

## Building

### Prerequisites

1. Install the [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) (version 2.0+)
2. Set environment variable: `export PICO_SDK_PATH=/path/to/pico-sdk`
3. Install ARM GCC toolchain

### Build Steps

```bash
git clone --recursive https://github.com/rh1tech/frank-idtech1.git
cd frank-idtech1

# one image into ./build (M2 HDMI)
./build.sh M2

# or by hand
cmake -S . -B build -DFRANK_BOARD=M2 -DFRANK_VIDEO_OUT=vga -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

### Build Options

| Option | Description |
|--------|-------------|
| `-DFRANK_BOARD=M2` | The board: M1 M2 NA NB FZ FN Z0 OP AF OL PB |
| `-DFRANK_VIDEO_OUT=hdmi` | `hdmi`, `vga`, `composite` or `cvbs`, where the board has it |
| `-DFRANK_VGA_BACKEND=hstx` | VGA through `hstx` (DispHSTX, GPIO12-19) or `pio` (any pins) |
| `-DFRANK_HDMI_BACKEND=pio` | HDMI through PIO on an HSTX board (as M1 and Z0 have it) |
| `-DIDTECH_CPU_MHZ=504` | Development: the image's starting clock instead of the safe 252 MHz |
| `-DFRANK_CONSOLE=usb` | Development: the native USB is a serial console (`~BOOT~` reboots into BOOTSEL) instead of the USB host |
| `-DFRANK_SDK_PATH=...` | Another frank-sdk checkout instead of the submodule |

### Release Builds

```bash
./release.sh 2.00
```

builds every board, output and clock into `release/`.

### Flashing

```bash
# With device in BOOTSEL mode:
picotool load -v -x m2_frank-idtech1_3_01.uf2
```

Or copy the UF2 file to the `RP2350` drive that appears in BOOTSEL mode.

When the native USB port is the keyboard/mouse host, the firmware has no USB
serial console and `picotool -f` cannot reboot it: hold BOOTSEL while
resetting or powering up.

## SD Card Setup

1. Format an SD card as FAT32
2. Place WAD files in an `idtech1` folder
3. The WAD list will automatically detect all supported WADs at startup
4. Save directories are created automatically per game

Settings saves each game's settings to its own config file, and
the board's settings to `frank-idtech1.ini` at the root of the card:

| Key | Values | Meaning |
|-----|--------|---------|
| `cpu_mhz` | 252, 378, 504 (default) | CPU clock |
| `psram_mhz` | 66, 84, 100, 126 (default), 168 | PSRAM clock at most (the board's top) |
| `flash_mhz` | 66, 84, 100, 126 (default) | Flash clock at most (the board's top) |
| `shift_x`, `shift_y` | -32..32 | Picture shift |
| `keyboard` | 0 US, 1 UK, 2 German, 3 French | Keyboard layout |
| `autostart` | a WAD file name, or empty | WAD to start at boot |
| `audio` | `auto`, `hdmi`, `speaker`, `headphones`, `hat` | Sound output (`auto`: the board's DAC or PWM) |
| `tv` | `pal`, `ntsc` | Composite TV system |
| `crt` | `off`, `scanlines`, `grille` | The CRT effect (HSTX HDMI boards) |
| `crt_strength` | 0..10 | How dark its scanlines are |
| `welcome` | 0, 1 | The welcome screen at boot |

The image starts at 252 / 66 / 66 MHz and moves to the clocks above (Settings > System). A start that hangs at them comes back at 252 / 66 / 66; Del held at power-on gives plain DVI, the sound on the board's output and 504 / 126 / 126 again.

### Where to Get WAD Files

**Shareware / Free:**
- **Doom Shareware** (`doom1.wad`): [Internet Archive](https://archive.org/details/DoomsharewareEpisode)
- **Heretic Shareware** (`heretic1.wad`): [Internet Archive](https://archive.org/details/Heretic_Shareware)
- **Strife Demo** (`strife0.wad`): [Internet Archive](https://archive.org/details/StrifeDemo)

**Full versions** can be purchased from [Steam](https://store.steampowered.com/) or [GOG](https://www.gog.com/):
- [The Ultimate Doom](https://store.steampowered.com/app/2280/Ultimate_Doom/)
- [Doom II](https://store.steampowered.com/app/2300/DOOM_II/)
- [Final Doom](https://store.steampowered.com/app/2290/Final_DOOM/)
- [Heretic: Shadow of the Serpent Riders](https://store.steampowered.com/app/2390/Heretic_Shadow_of_the_Serpent_Riders/)
- [Hexen: Beyond Heretic](https://store.steampowered.com/app/2360/HeXen_Beyond_Heretic/)
- [Hexen: Deathkings of the Dark Citadel](https://store.steampowered.com/app/2370/HeXen_Deathkings_of_the_Dark_Citadel/)
- [Strife: Veteran Edition](https://store.steampowered.com/app/317040/The_Original_Strife_Veteran_Edition/)

## Controls

### WAD Selector

| Key | Action |
|-----|--------|
| Up / Down, W / S | Select a WAD |
| PgUp / Home, PgDn / End | First / last WAD |
| Enter, Space | Start |
| Any key during the countdown | Stay in the list instead of starting the "start at boot" WAD |
| Del (held at power-on, or pressed here) | Back to plain DVI: the sound goes back from HDMI to Auto (saved), for a monitor that shows nothing |

### Keyboard (defaults; every key can be changed in F12 > Keys)

| Key | Doom | Heretic | Hexen | Strife |
|-----|------|---------|-------|--------|
| Arrows | Move / turn | Move / turn | Move / turn | Move / turn |
| , / . | Strafe left / right | Strafe | Strafe | Strafe |
| Right Ctrl | Fire | Fire | Fire | Fire |
| Space | Use / open | Use | Use | Use |
| Right Alt | Strafe on | Strafe on | Strafe on | Strafe on |
| Right Shift | Run | Run | Run | Run |
| 1-8 | Weapons | Weapons | Weapons | Weapons |
| Tab | Automap | Automap | Automap | Automap |
| PgUp / Ins / Home | | Fly up / down / center | Fly up / down / center | |
| PgDn / Del / End | | Look up / down / center | Look up / down / center | Look up / down |
| [ / ] | | Inventory left / right | Inventory left / right | Inventory left / right |
| Enter | | Use artifact | Use artifact | Use item |
| Backspace | | Tome of power | Use all artifacts | Drop item |
| / | | | Jump | Jump |
| 5-0, \\ | | | Artifact hot keys | |
| H / Q / W | | | | Use health / query / mission |
| Esc | Menu | Menu | Menu | Menu |
| F1-F11 | Help, save, load, volume, detail, quick save, end game, messages, quick load, quit, gamma | same | same | same |
| - / = | Smaller / bigger view | same | same | same |
| Pause | Pause | Pause | Pause | Pause |
| **F12** | **Settings window** | same | same | same |

Automap: - / = zoom, 0 whole map, F follow, G grid, M mark, C clear marks.

### Mouse

- Move left/right: turn; forward/back: move (unless "No vertical" is on)
- Left button: fire; right button: strafe on; middle button: move forward (rebindable in F12 > Mouse buttons)

### Gamepad

- Left stick: move and strafe; right stick: turn and look (swappable)
- D-pad: arrow keys; Start: game menu; Back: settings window
- RT fire, A use, LT run, LB/RB previous/next weapon, Y automap, B jump (Hexen/Strife), X use artifact (rebindable in F12 > Gamepad > Buttons)
- In the game's menu: A / RT select, B back, Y / X answer yes / no
- In the WAD selector and the settings window: A / RT / Start select, B back, LB / RB page up / down
- NES/SNES pad: D-pad moves, NES A / SNES B fire, NES B / SNES Y use, SNES A run, SNES X automap, L/R weapons, Start menu, Select settings

## Settings Window (F12)

F12 (or a gamepad's Back / Select) opens the settings window over any game.
Up/Down move, Enter or Right opens a group, Left/Right change a value, Enter
runs an action, Esc goes back and closes; a letter jumps to the next row
starting with it. Changes apply at once; **Save settings** writes them to
the SD card. Rows that don't apply to the running game are hidden.

| Group | Setting | Values |
|-------|---------|--------|
| **Audio** | Master volume | 0-16, everything the board plays |
| | SFX volume, Music volume | 0-15 |
| | Voice volume | 0-15 (Strife) |
| | Channels | 1-16 sounds at once (from the next game start) |
| | Device | Auto (the board's DAC or PWM), HDMI, Speaker, Headphones (the codec's two outputs), HAT (PCM5122); only the board's own are shown; switches at once |
| | Output | Stereo, Swapped, Mono |
| **Controls** | Mouse speed | 0-9 |
| | Mouse scale | 1-8 mouse counts per game unit |
| | Acceleration | 10-40 (10 off, 20 doubles fast movements) |
| | Accel. from | 0-32, the speed where acceleration starts |
| | Invert X, Invert Y | On/Off |
| | No vertical | The mouse only turns |
| | Always run | On/Off |
| | Double-click | Double-click forward or strafe to use |
| | Keyboard | US, UK, German, French |
| **Keys** | Movement, fire, use, strafe, run, jump, fly, look, inventory, items, weapons 1-8, previous/next weapon, pause | Enter, then press the new key; Esc cancels. A key already in use moves to the old one's place |
| **Artifact keys** | Heretic and Hexen artifact hot keys | |
| **Automap keys** | Automap, zoom in/out, whole map, follow, grid, mark, clear marks | |
| **Menu keys** | Help, save, load, volume, detail, quick save, end game, messages, quick load, quit, gamma, bigger/smaller view | |
| **Mouse buttons** | Fire, strafe on, forward, backward, run, use, jump, previous/next weapon, inventory, use artifact | None, Left, Right, Middle |
| **Gamepad** | Buttons | A pad button for each action |
| | Analog | Off: the sticks act like the D-pad |
| | Turn speed, Move speed, Look speed | 0-20 |
| | Dead zone | 0-50 % |
| | Invert look, Swap sticks | On/Off |
| **Display** | Screen size | 3-11 |
| | Detail | High, Low (Doom) |
| | Gamma | Off, levels 1-4 |
| | Messages | On/Off |
| | Dialog text | On/Off (Strife) |
| | FPS counter | On/Off |
| | Shift X, Shift Y | -32..32 pixels, for a TV that cuts the edges off |
| | TV system | PAL, NTSC (composite builds) |
| **System** | CPU | Build, 252, 378, 504 MHz, those the build's output can take (from the next start) |
| | PSRAM | Build, 84, 100, 133, 166 MHz (from the next start) |
| | Start at boot | Start the running WAD at boot; a key within 3 s shows the list |
| **Save settings** | | Writes the game's config file and `frank-idtech1.ini` |
| **Quit to WADs** | | Back to the WAD selector (asks first) |

A CPU or PSRAM clock that doesn't work doesn't lock the board out: if the
board doesn't reach the WAD selector with it, the next start goes back to the
build's clocks.

## License

GNU General Public License v2. See [LICENSE](LICENSE) for details.

This project is based on:
- [Chocolate Doom](https://www.chocolate-doom.org/) (Doom, Heretic, Hexen, and Strife source ports)
- [doomgeneric](https://github.com/ozkl/doomgeneric) by ozkl
- [rp2040-doom](https://github.com/kilograham/rp2040-doom) by Graham Sanderson (OPL and Pico optimizations)
- [EMU8950](https://github.com/digital-sound-antiques/emu8950) by Mitsutaka Okazaki (OPL2 emulator)
- [frank-sdk](https://github.com/rh1tech/frank-sdk) (MIT): the board support, video, audio, input and storage drivers, with their own credits (Pico-PIO-USB, DispHSTX, pico_hdmi, pico-speccy, murmgenesis)

## Author

Mikhail Matveev <xtreme@rh1.tech>

## Acknowledgments

- id Software for the Doom engine
- Raven Software for Heretic and Hexen
- Rogue Entertainment for Strife
- The Chocolate Doom team for the clean portable source ports
- Graham Sanderson for the incredible RP2040 optimizations and EMU8950 ARM assembly
- The Raspberry Pi foundation for the RP2350 and Pico SDK
