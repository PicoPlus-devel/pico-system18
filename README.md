# pico-system18

**pico-system18** is an emulator of ten arcade games of Sega's System 18 board, **Michael Jackson's Moonwalker**, **Shadow Dancer**, **Alien Storm**, **Bloxeed**, **Clutch Hitter**, **D. D. Crew**, **Desert Breaker**, **Hammer Away**, **Laser Ghost** and **Wally wo Sagase!**, for RP2350-based microcontroller boards with PSRAM, with video and audio over HDMI. Besides HDMI, LCD screens are supported, starting with the [Fruit Jam Touch Deck](#fruit-jam-touch-deck). It emulates the board: the 68000 main CPU at 10 MHz and the 315-5195 memory mapper, the 315-5296 I/O chip, the tile generator with two scrolling layers and a text layer, the sprite generator, the 315-5313 video display processor (the video chip of the Mega Drive) as an additional layer, the 171-5874, 171-5987 and 837-7525 ROM boards, the Intel 8751 microcontroller that protects Moonwalker, the light guns of Laser Ghost and the trackballs of Wally wo Sagase!, and the sound board, a Z80 at 8 MHz with two Yamaha YM3438 FM chips and a Ricoh RF5C68 for the sampled sound. The emulation is based on the segas18 driver of [MAME](https://www.mamedev.org/) with MAME's System 16 and 315-5313 video devices, the 68000 core [Musashi](https://github.com/kstenerud/Musashi), and MAME's Z80, MCS-51, YM2612/YM3438 and RF5C68 emulations.

It runs on the [Adafruit Fruit Jam](https://www.adafruit.com/product/6200), the [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) with the Adafruit DVI breakout, the [Adafruit Metro RP2350](https://github.com/PicoPlus-devel/pico-infonesPlus#adafruit-metro-rp2350) with PSRAM, the [Murmulator M2](https://murmulator.ru), the [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130) with PSRAM, the [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Pimoroni Pico Plus 2, the [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3), and the [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) with PSRAM; see [Supported hardware](#supported-hardware).

The Adafruit Fruit Jam can also be used with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor; see [Fruit Jam Touch Deck](#fruit-jam-touch-deck).

It uses the same menu, display, audio and controller framework as this family of emulators:

- NES: [pico-infonesPlus](https://github.com/PicoPlus-devel/pico-infonesPlus)
- Super Nintendo: [pico-snesPlus](https://github.com/PicoPlus-devel/pico-snesPlus)
- Sega Master System / Game Gear: [pico-smsplus](https://github.com/PicoPlus-devel/pico-smsplus)
- Game Boy / Game Boy Color: [pico-peanutGB](https://github.com/PicoPlus-devel/pico-peanutGB)
- Sega Mega Drive / Genesis: [pico-genesisPlus](https://github.com/PicoPlus-devel/pico-genesisPlus)
- OutRun: [pico-outrun](https://github.com/PicoPlus-devel/pico-outrun)
- 1943 and 1943 Kai: [pico-1943](https://github.com/PicoPlus-devel/pico-1943)
- Salamander and Lifeforce: [pico-salamander](https://github.com/PicoPlus-devel/pico-salamander)
- Double Dragon and Double Dragon II: [pico-ddragon](https://github.com/PicoPlus-devel/pico-ddragon)
- Contra: [pico-contra](https://github.com/PicoPlus-devel/pico-contra)
- Rastan: [pico-rastan](https://github.com/PicoPlus-devel/pico-rastan)
- Teenage Mutant Ninja Turtles and M.I.A.: [pico-tmnt](https://github.com/PicoPlus-devel/pico-tmnt)
- Golden Axe, Altered Beast and other System 16 games: [pico-system16](https://github.com/PicoPlus-devel/pico-system16)
- RoboCop: [pico-robocop](https://github.com/PicoPlus-devel/pico-robocop)
- RoboCop 2: [pico-robocop2](https://github.com/PicoPlus-devel/pico-robocop2)
- Bubble Bobble and Tokio: [pico-bublbobl](https://github.com/PicoPlus-devel/pico-bublbobl)
- Zero Wing, Hellfire, Out Zone and Truxton: [pico-toaplan](https://github.com/PicoPlus-devel/pico-toaplan)
- Galaga '88, Pac-Mania, Splatterhouse and other Namco System 1 games: [pico-namcos1](https://github.com/PicoPlus-devel/pico-namcos1)
- Ghouls'n Ghosts, Final Fight, Street Fighter II and other CPS1 games: [pico-cps1](https://github.com/PicoPlus-devel/pico-cps1)
- Phoenix: [pico-phoenix](https://github.com/PicoPlus-devel/pico-phoenix)
- Moon Cresta: [pico-mooncresta](https://github.com/PicoPlus-devel/pico-mooncresta)
- Pac-Man, Galaga, 1942 and other games: [pico-galagino](https://github.com/PicoPlus-devel/pico-galagino)

**The ROM sets are not included and must be supplied by the user.** They are copyright Sega and are not distributed with this project.

**updateAll can download the ROM sets.** updateAll, the ROM set installer included in every release as `updateAll.exe` (Windows; a Python version for Linux and macOS is available in pico-bootLoader), downloads the sets from a third-party database when they are not at hand and installs them on the SD card. The user remains responsible for holding the rights to the sets. See [Game data](#game-data).

The emulator can also be started from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), from the first release after v0.14.1 on; it appears there in the Arcade category.

***

## Getting started

1. **Flash the emulator.** Download the `.uf2` for your board from the [Releases](https://github.com/PicoPlus-devel/pico-system18/releases) page; the possible configurations are listed under [Supported hardware](#supported-hardware), with the file name for each board and a link to the wiring instructions. Hold BOOTSEL, connect the board over USB, and copy the `.uf2` onto the `RP2350` drive that appears.
2. **Prepare the SD card.** Format a microSD card as FAT32 (recommended) or exFAT. The board creates a folder for each game below `/roms/arcade` (`MWALK`, `SHDANCER`, `ASTORM` and so on; see [Game data](#game-data)) the first time it starts with the card inserted, and shows which files are missing.
3. **Copy the ROM sets.** Copy MAME's zip of each game, such as `mwalk.zip`, into the folder of that game, with a card reader or through [USB drive mode](#usb-drive-mode) from the screen that reports the missing files. One game is enough. The ROM sets are not part of this project, and holding the rights to them is the user's responsibility; [Game data](#game-data) describes which versions are accepted and how the files are recognised, and how `updateAll`, included in every release, installs the sets from a Windows computer.
4. **Play.** Insert the card and power on the board. With more than one game on the card, a carousel offers them (see [Choosing a game](#choosing-a-game)); with one, it starts. Press **SELECT** to insert a coin and **START** to start a game.

***

## Screenshots

The [graphical menu](#graphical-menu) of the program:

<table>
  <tr>
    <td><img width="250" alt="The splash screen, with an arcade cabinet and the credits" src="docs/screenshots/menu-splash.png" /></td>
    <td><img width="250" alt="The game list, with the title screens of the games" src="docs/screenshots/menu-list.png" /></td>
    <td><img width="250" alt="The settings menu over a running game" src="docs/screenshots/menu-settings.png" /></td>
  </tr>
  <tr>
    <td align="center">Splash screen</td>
    <td align="center">Game list</td>
    <td align="center">Settings over the running game</td>
  </tr>
</table>

The games as the emulator draws them. The pictures were captured with the [host test harness](#host-test-harness), which runs the same emulation as the firmware; on the board the 320 x 224 picture is shown in the middle of the display, between two black bands, and Desert Breaker and Hammer Away upright, as with *Tate mode* off. `tools/screenshots.sh` makes them again from your own ROM sets.

<table>
  <tr>
    <td align="center"><img width="320" alt="Moonwalker: round 1, the cavern, in the attract mode" src="docs/screenshots/mwalk-cavern.png" /></td>
    <td align="center"><img width="320" alt="Moonwalker: Dance Magic, Michael in a beam of light" src="docs/screenshots/mwalk-dance.png" /></td>
  </tr>
  <tr>
    <td align="center">Michael Jackson's Moonwalker</td>
    <td align="center">Dance Magic</td>
  </tr>
  <tr>
    <td align="center"><img width="320" alt="Shadow Dancer: the ninja and his dog fight two men at an airport" src="docs/screenshots/shdancer-airport.png" /></td>
    <td align="center"><img width="320" alt="D. D. Crew: a fight in front of a merry-go-round" src="docs/screenshots/ddcrew-carousel.png" /></td>
  </tr>
  <tr>
    <td align="center">Shadow Dancer</td>
    <td align="center">D. D. Crew</td>
  </tr>
  <tr>
    <td align="center"><img width="320" alt="Alien Storm: a spaceship bombs the street, Gordon's special weapon" src="docs/screenshots/astorm-ship.png" /></td>
    <td align="center"><img width="320" alt="Alien Storm: an alien between the shelves of a shop, seen from the player's eyes" src="docs/screenshots/astorm-shop.png" /></td>
  </tr>
  <tr>
    <td align="center">Alien Storm</td>
    <td align="center">Alien Storm, the shop</td>
  </tr>
  <tr>
    <td align="center"><img width="320" alt="Bloxeed: two players against each other, explained in the attract mode" src="docs/screenshots/bloxeed-versus.png" /></td>
    <td align="center"><img width="320" alt="Clutch Hitter: a batter waits for the pitch" src="docs/screenshots/cltchitr-bat.png" /></td>
  </tr>
  <tr>
    <td align="center">Bloxeed</td>
    <td align="center">Clutch Hitter</td>
  </tr>
  <tr>
    <td align="center"><img width="224" alt="Desert Breaker: a large tank fires at the player, upright" src="docs/screenshots/desertbr-tank.png" /></td>
    <td align="center"><img width="224" alt="Hammer Away: a helicopter fires two missiles above tanks, upright" src="docs/screenshots/hamaway-missiles.png" /></td>
  </tr>
  <tr>
    <td align="center">Desert Breaker</td>
    <td align="center">Hammer Away</td>
  </tr>
  <tr>
    <td align="center"><img width="320" alt="Laser Ghost: a monster in a street with shops" src="docs/screenshots/lghost-street.png" /></td>
    <td align="center"><img width="320" alt="Wally wo Sagase!: people on flying carpets above a city" src="docs/screenshots/wwallyj-carpets.png" /></td>
  </tr>
  <tr>
    <td align="center">Laser Ghost</td>
    <td align="center">Wally wo Sagase!</td>
  </tr>
</table>

***

## Status and limitations

> [!NOTE]
> This is work in progress. Development and testing take place on the host test harness and on the Adafruit Fruit Jam, with a monitor and with the Touch Deck; the other boards need more testing.

Worth knowing before you start:

- **PSRAM is required.** A game's data, 0.7 to 7.9 MB, is built in PSRAM each time it starts, which takes up to about six seconds; a bar shows the progress. A board without PSRAM shows a screen that says so.
- **Desert Breaker also uses the flash.** Its data, 10.7 MB, does not fit in 8 MB of PSRAM. The first time it is started, 2.8 MB of it is copied into the part of the flash that the program does not use. Later starts use the copy, as long as nothing else was written there.
- **The games run at 60 Hz**, the rate of the display, which is 4.8% faster than the arcade board's 57.23 Hz. In the busiest scenes of Alien Storm, Desert Breaker, Hammer Away, Laser Ghost and, to a lesser degree, Wally wo Sagase!, some pictures are left out: the display then shows at least about 40 new pictures per second instead of 60. The speed of the game and its sound do not change.
- **Flashing effects are softened.** Some of the games flash large parts of the picture many times a second, which can trigger seizures in people with photosensitive epilepsy. By default these effects are held still or softened; see [Flashing effects](#flashing-effects). This reduces the risk, but does not remove it.
- **Two players**, each with a controller. The cabinets for three or four players are not offered.
- **Only the decrypted versions are supported.** Except for Shadow Dancer and Hammer Away, the original boards run the games on a Hitachi FD1094, a 68000 that decrypts its program as it runs. MAME has sets with the program decrypted, and these are the ones used; see [Game data](#game-data).
- **Desert Breaker and Hammer Away are vertical games.** With *Tate mode* off they are shown upright; *Tate mode* shows them full screen for a monitor turned on its side. See [Tate mode](#tate-mode).
- **No save states, and high scores are not kept.** A high score survives until the board is reset or powered off.
- **The DIP switches start at MAME's defaults.** They can be changed in the settings menu; see [DIP switches](#dip-switches).

***

## Game data

Ten games are supported. Each has its own folder on the SD card:

| Game | Zip | Versions (MAME sets), in the order they are used | SD card folder |
| --- | --- | --- | --- |
| Michael Jackson's Moonwalker (1990) | `mwalk.zip` | `mwalkd` (World), `mwalkud` (US), `mwalkjd` (Japan) | `/roms/arcade/MWALK` |
| Shadow Dancer (1989) | `shdancer.zip` | `shdancer` (World), `shdancer1` (US), `shdancerj` (Japan) | `/roms/arcade/SHDANCER` |
| Alien Storm (1990) | `astorm.zip` | `astorm3d` (World), `astormud` (US), `astormjd` (Japan) | `/roms/arcade/ASTORM` |
| Bloxeed (1989) | `bloxeed.zip` | `bloxeedd` (Japan) | `/roms/arcade/BLOXEED` |
| Clutch Hitter (1991) | `cltchitr.zip` | `cltchitrd` (US), `cltchitrjd` (Japan) | `/roms/arcade/CLTCHITR` |
| D. D. Crew (1991) | `ddcrew.zip` | `ddcrew2d` (World), `ddcrewj2d` (Japan), `ddcrewd` (World, 3 players), `ddcrew1d` (World, 4 players), `ddcrewud` (US, 4 players), `ddcrewjd` (Japan, 4 players) | `/roms/arcade/DDCREW` |
| Desert Breaker (1992) | `desertbr.zip` | `desertbrd` (World), `desertbrjd` (Japan) | `/roms/arcade/DESERTBR` |
| Hammer Away (1991, prototype) | `hamaway.zip` | `hamaway` (Japan) | `/roms/arcade/HAMAWAY` |
| Laser Ghost (1990) | `lghost.zip` | `lghostd` (World), `lghostud` (US) | `/roms/arcade/LGHOST` |
| Wally wo Sagase! (1992) | `wwallyj.zip` | `wwallyjd` (Japan, rev. B), `wwallyjad` (Japan, rev. A) | `/roms/arcade/WWALLYJ` |

The first complete version is used, in the order of the table. MAME's merged zip of a game holds all of its versions.

Copy a set to its folder in either form:

- **The zip as it is**, such as `mwalk.zip`. Merged, split and non-merged sets all work. In MAME's merged zip the clones are in subfolders of the archive; they are found there. A split clone set, such as `mwalkd.zip`, needs its parent's zip, `mwalk.zip`, in the same folder.
- **The files, unzipped.** Subfolders named after the set or its clones (`mwalk`, `mwalkd`, ...), which unzipping commonly produces, are searched as well.

Files are recognised by their size and CRC32, so a corrupt or different file is never loaded, and their names do not matter. Unzipped files under their MAME names, as updateAll installs them, are found faster: their CRC32 is checked when the game is started rather than when the board starts. The board creates the folders on first start.

**updateAll installs the sets.** `updateAll.exe`, a program for Windows 10 and 11, is included in every release of pico-system18, among the files at the end of the release page. It runs on a computer with the SD card inserted: it takes the zips from a folder of your choice, or downloads them when they are not there, and writes the sets, unzipped, into their folders. It installs the first version of each game in the table; with split sets, put the clone's zip, such as `mwalkd.zip`, next to its parent's in the zip folder. It is a single file and needs no installation. The program is not signed, so Windows may show "Windows protected your PC" the first time it is started; select **More info**, then **Run anyway**.

1. Start `updateAll.exe`. It selects a removable drive by itself; under **SD card**, check that it is the card, or choose another.
2. Under **Zip folder**, choose the folder with the MAME zips you already have, if any.
3. Under **Sets to install**, untick the sets that are not wanted. updateAll also installs the sets of other applications of this family, such as pico-galagino and pico-system16; pico-system18 needs only the sets of the games in the table above. The **Status** column shows which sets are already complete on the card.
4. Select **Install**.

By default, zips that are not in the zip folder are downloaded from [ArcadeROMsDB_MiSTer](https://github.com/zakk4223/ArcadeROMsDB_MiSTer), a third-party database that is not part of this project. The user is responsible for holding the rights to the ROM sets, whether they are supplied as zips or downloaded. To use only your own zips, untick **Download missing files**.

updateAll is maintained in [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), whose SD-card archive carries it as well. The same installer is also available there as a Python script, `updateAll.py`, for Linux and macOS, and as a PowerShell script, `updateAll.ps1`. The [updateAll README](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/updateAll/README.md) describes all three and their options.

When no set is complete, the board shows a screen that names the missing files. **SELECT** opens the settings menu from that screen; its *USB drive mode* shows the SD card on a computer, so the ROM sets can be copied to it without removing the card. After leaving the menu, the board restarts and looks for the sets again.

***

## Supported hardware

An RP2350 board with PSRAM is required, and video must run over HSTX or go to the display of the [Fruit Jam Touch Deck](#fruit-jam-touch-deck). Only the nine hardware configurations below are built; the build stops with an error for RP2040 boards and for the configurations that use the bit-banged PicoDVI driver.

| HW_CONFIG | Hardware | Binary |
| --- | --- | --- |
| 2 | [Pimoroni Pico Plus 2](https://shop.pimoroni.com/products/pimoroni-pico-plus-2?variant=42092668289107) with the [Adafruit DVI Breakout](https://www.adafruit.com/product/4984) and a microSD breakout, on a breadboard or on the [PicoNES PCB](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md). A Raspberry Pi Pico 2 has no PSRAM and cannot run the games. | `picoSystem18_AdafruitDVISD_pico2_arm.uf2` |
| 5 | [Adafruit Metro RP2350](https://github.com/PicoPlus-devel/pico-infonesPlus#adafruit-metro-rp2350) with PSRAM | `picoSystem18_AdafruitMetroRP2350_arm.uf2` |
| 8 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) | `picoSystem18_AdafruitFruitJam_arm_piousb.uf2` |
| 13 | [Murmulator M2](https://murmulator.ru) | `picoSystem18_MurmulatorM2_arm.uf2` |
| 14 | [Adafruit Feather RP2350 with HSTX Port](https://www.adafruit.com/product/6130) with 8 MB PSRAM, TLV320DAC3100 I2S DAC and microSD breakout | `picoSystem18_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2` |
| 15 | [Olimex RP2040-PICO-PC](https://www.olimex.com/Products/MicroPython/PICO/RP2040-PICO-PC/) with a Pimoroni Pico Plus 2 | `picoSystem18_OlimexPicoPC_arm.uf2` |
| 17 | [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3) | `picoSystem18_PicoComputer3_arm.uf2` |
| 18 | [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero), with PSRAM fitted | `picoSystem18_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2` |
| 19 | [Adafruit Fruit Jam](https://www.adafruit.com/product/6200) with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) | `picoSystem18_AdafruitFruitJamTouchDeck_arm_piousb.uf2` |

Notes per configuration:

- **HW_CONFIG 5**: only a Metro RP2350 with a PSRAM chip runs the games. This configuration has not been tested on the board.
- **HW_CONFIG 8**: no additional hardware is required apart from one or two USB game controllers. Button 2 switches the NeoPixel VU meter on and off.
- **HW_CONFIG 14**: the Feather RP2350 is sold [with 8 MB PSRAM onboard](https://www.adafruit.com/product/6130) and [without PSRAM](https://www.adafruit.com/product/6000); only the variant with PSRAM, or one with a PSRAM chip soldered on, runs the games.
- **HW_CONFIG 15**: a board with PSRAM is required, with its chip select on GPIO 8 or GPIO 47. A NES or SNES controller can be connected to the UEXT connector: clock on GPIO 5, latch on GPIO 9 and data on GPIO 20.
- **HW_CONFIG 17**: the Pico Computer 3 has 8 MB of PSRAM on the board. Up to two NES or SNES controllers and a Wii Classic controller connect to its I/O header H4; see [Pico Computer 3](https://github.com/PicoPlus-devel/pico-infonesPlus#pico-computer-3) in the pico-infonesPlus readme.
- **HW_CONFIG 18**: a PCB for the [Waveshare RP2350-PiZero](https://www.waveshare.com/rp2350-pizero.htm), designed by Liu Szuping ([szuping](https://github.com/szuping)). A PSRAM chip has to be soldered onto the RP2350-PiZero; a board that combines it with a non-Winbond flash chip needs the [flash_config fix](https://github.com/PicoPlus-devel/pico-infonesPlus#psram-with-a-non-winbond-flash-chip) first. During play, some TVs and monitors lose the picture for a few seconds at a time, while others show it without interruption. This is a limitation of the RP2350-PiZero at 384 MHz. See [PCB with Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) in the pico-infonesPlus readme.
- **HW_CONFIG 19**: the Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display in place of a monitor; see [Fruit Jam Touch Deck](#fruit-jam-touch-deck).
- **Audio** is sent over HDMI by default. Configurations 8, 13, 14, 17 and 18 also have an I2S audio output, selected with *External Audio* in the settings menu; on the Fruit Jam, plugging in headphones selects it automatically. Configurations 2 and 5 have HDMI audio only. Configuration 15 plays the sound through HDMI and the board's audio jack at the same time. Configuration 19 has no HDMI output and always plays the sound through the speaker or the headphone jack of the Fruit Jam.

For wiring and assembly instructions, see the setup sections of the [pico-infonesPlus README](https://github.com/PicoPlus-devel/pico-infonesPlus#setup). Flashing works the same for every board: hold BOOTSEL while connecting the board over USB, then copy the `.uf2` file onto the USB drive that appears.

***

## Overclocking

All nine configurations run at **384 MHz at 1.35 V**, as pico-salamander and pico-outrun do. The clock is fixed, and the *Overclock* entry of the settings menu is not shown. The 68000, the 8751 and the drawing run on the first core; the second core feeds the display and runs the sound board in between, a frame behind. When a frame takes longer than the display allows, the next picture is not drawn, so the game and its sound keep their speed.

Use this software at your own risk. I am not responsible in any way for damage to your board and/or connected peripherals caused by using this software or by incorrect wiring or voltages.

***

## Fruit Jam Touch Deck

<img src="docs/images/TouchDeck.jpg" width="400" alt="The Fruit Jam Touch Deck 2.8-inch display (Rev A) on a Fruit Jam">

The [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) is a 320 x 240 display that plugs onto the Fruit Jam and is used instead of a monitor. There is no HDMI output. Flash `picoSystem18_AdafruitFruitJamTouchDeck_arm_piousb.uf2` instead of the Fruit Jam binary.

- The picture is shown as on a monitor, one pixel of the game to one pixel of the display.
- Desert Breaker and Hammer Away, with *Tate mode* off, are shown upright in the middle of the display, scaled to its height. *Bottom left* and *Bottom right* show them one pixel of the game to one pixel of the display, for the Fruit Jam turned on its side; see [Tate mode](#tate-mode).
- The settings menu does not offer the screen mode, the scanline type, *External Audio* or the overscan fix for the menus: the display has no scanlines and no overscan, and the sound always comes from the speaker or the headphone jack of the Fruit Jam.
- The touch screen and the buttons of the Touch Deck are not used.
- The USB-C port of the Fruit Jam appears on a computer as a serial port that carries the emulator's log messages, and in [USB drive mode](#usb-drive-mode) also as a drive.


***

## SD card setup

The SD card holds the ROM sets and the settings, and is required.

1. **The ROM sets.** Format the card as FAT32 (recommended) or exFAT and copy each set into the folder of its game, such as `/roms/arcade/MWALK`; see [Game data](#game-data). The folders are created automatically on first start.
2. **Settings.** Screen mode, audio output, *Tate mode* and the other options of the settings menu are stored in `/settings_ARC.dat` in the root of the card. The file is shared by all arcade games of this family. The DIP switches are kept per game in `/SAVES/SYSTEM18`, in a file with the name of the game's folder (`MWALK.DIP`, `ASTORM.DIP`, ...), and the game chosen last in `/SAVES/SYSTEM18/LASTSET.TXT`.

There are no save files: the games have no save states, and high scores are not written to the card.

***

## Choosing a game

With more than one set on the card, the board starts with a carousel of the games found: the title screen of each game, with its name and version to the right of it. The selected game is shown in colour in the middle of the screen, the games before and after it in grey above and below. **UP** and **DOWN** move one game, **LEFT** and **RIGHT** three, and the list wraps around; **A** or **START** starts the selected game, and **SELECT** opens the settings menu. The bottom line shows the buttons with the names they have on the connected controller, such as O on a DualShock 4. With **Pictures in list** turned off in the settings menu, the carousel is a list of names only. The carousel opens on the game played last and waits until a game is chosen. While a game runs, *Quit game* in the settings menu returns to the carousel. With one set on the card, that game starts after the splash screen.

When pico-bootLoader's attract mode starts the emulator, the carousel runs on to a randomly chosen game, which blinks and then starts. Any button stops the carousel on the game in the middle. Attract mode leaves Desert Breaker out as long as its data has not been copied into flash.

### Graphical menu

<img src="docs/screenshots/menu.png" alt="The splash screen, the game list, the settings over a running game and the list with another game selected">

- The game list, the settings and the messages have the same look, with the colors selected with **Theme** in the settings menu: *Dark*, *Light* or *NES grey*. The settings open in a panel; during a game, the game remains visible around and through it.
- Changed settings are saved when the settings are closed, also when that is done with an entry such as *Reset Game*. **UNDO** takes back the changes made since the settings were opened, and **DEFAULT** restores the default values; SELECT goes to these two buttons. A change that restarts the board or the game asks for confirmation first.
- The monitor of the cabinet on the splash screen shows a title screen and a few seconds of the game, repeated for as long as the splash screen is shown.
- A short tune is played with the splash screen, and the line under the title ends in a firework on its last chord. The game list then opens as a circle from the firework. The tune starts 4 seconds after the video signal, because a monitor needs a few seconds before it shows a picture. Any button closes the splash screen and ends the tune. The tune can be turned off with **Startup tune** in the settings menu. The splash screen is not shown when the emulator is started from pico-bootLoader.
- With **Pictures in list** in the settings menu, opened from the game list, the title screens in the list are turned on or off.
- With **Button clicks** in the settings menu, a short click is heard when a button is pressed in the game list or the settings. It is off by default.
- **System info** in the settings menu shows the version, the board the program was built for, a QR code that links to this repository, and the available space and size of the SD card, the flash memory, the internal SRAM and PSRAM.

***

## USB drive mode

The SD card can be handed to a computer as an ordinary USB mass storage device, so the ROM sets can be copied onto it without moving the card to a card reader.

Open the settings menu (**SELECT** in the carousel, **SELECT + START** during a game), select **USB drive mode**, and connect the board's USB port to a computer. The card is unmounted and appears on the computer as a removable drive. Copy or delete files, then eject the drive on the computer: the card is remounted and the game resumes.

**B** also leaves the screen. If no computer has claimed the drive within twenty seconds, it closes by itself. The entry is also available on the screen that reports missing game data; after leaving the menu from that screen, the board restarts and looks for the sets again.

On the Fruit Jam with the [Touch Deck](#fruit-jam-touch-deck) (HW_CONFIG 19), the USB-C port is also the serial port for log messages. Entering and leaving USB drive mode disconnects and reconnects the port for about a second, as the drive is added to it and removed again.


***

## Controllers

| Controller | What works |
| --- | --- |
| USB gamepad (XInput, DualShock 4 / DualSense, generic HID, 8BitDo) | Everything. The *Button Layout* setting chooses the buttons; see [In-game controls](#in-game-controls). |
| USB keyboard | Everything: the arrow keys move, **Z**, **X** and **C** are the buttons, **S** is Start and **A** is Coin. In the menus, Enter selects and Esc goes back. |
| SNES controller on the GPIO port | Everything. |
| NES controller (USB or GPIO port) | Everything, except the third button of Shadow Dancer, Alien Storm, Clutch Hitter, Desert Breaker and Hammer Away: **B** is button 1 and **A** is button 2. |
| Wii Classic / SNES-Classic-mini pad (I2C port) | Everything, with the same button labels as the SNES controller. Player 1 only. |

Two players play together, each with a controller. The first USB controller or keyboard, the controller on the first GPIO port and the Wii Classic controller are combined into player 1; the second USB controller and the controller on the second GPIO port into player 2.

***

## In-game controls

Most of the games have an eight-way joystick and one to three buttons for each player:

| Game | Button 1 | Button 2 | Button 3 |
| --- | --- | --- | --- |
| Michael Jackson's Moonwalker | Attack | Dance Magic | - |
| Shadow Dancer | Attack | Jump | Ninja magic |
| Alien Storm | Attack | Roll | Special weapon |
| Bloxeed | Turn the block | Turn the block | - |
| Clutch Hitter, at bat | Bunt | - | Swing |
| D. D. Crew | Attack | Jump | - |
| Desert Breaker | Shoot | Run | Bomb, where the game offers it |
| Hammer Away | Guns, with missiles at targets on the ground | Guns | Homing missile |
| Laser Ghost | Fire | Special weapon | - |
| Wally wo Sagase! | Point out | - | - |

**Laser Ghost** was played with guns on stands. Here the D-pad moves a sight over the picture, slowly at first and faster the longer it is held. The sight disappears after five seconds without input. The cabinet has no start buttons: a game starts with button 1, and **START** does the same. **Wally wo Sagase!** was played with trackballs, which the D-pad replaces in the same way.

On a NES controller, **B** is button 1 and **A** button 2. On a controller with four face buttons (SNES, Xbox, PlayStation, Wii Classic), the *Button Layout* setting in the settings menu chooses the buttons, as in pico-infonesPlus. **NES**, the default, uses them as a NES controller: the bottom button is button 1 and the right one button 2. **SNES** uses them as SNES games do: the left button is button 1 and the bottom one button 2. The other two face buttons are button 3, or button 1 in a game without a third button. All arcade games share the setting.

| Action | NES controller | Button Layout SNES | Button Layout NES | Keyboard |
| --- | --- | --- | --- | --- |
| Button 1 | B | Y | B | Z |
| Button 2 | A | B | A | X |
| Button 3 | - | A or X | Y or X | C or V |

The two layout columns name the buttons as on a SNES controller. On an Xbox pad, SNES Y, B, A and X are X, A, B and Y; on a PlayStation pad they are Square, Cross, Circle and Triangle.

| Action | SNES / Wii Classic | Xbox pad | PlayStation pad | Keyboard |
| --- | --- | --- | --- | --- |
| Move | D-pad | D-pad | D-pad | Arrow keys |
| 1 player start | Start | Menu | Options | S |
| 2 player start | Start on the second controller | Menu on the second controller | Options on the second controller | - |
| Insert a coin | Select (on release) | View | Share | A |
| Frame rate display on/off | Start + A | Menu + B | Options + Circle | S + X |
| Settings menu | Select + Start | View + Menu | Share + Options | A + S |

A coin is inserted when SELECT is released, and only when no other button was pressed while it was held, so opening the settings menu does not insert a coin. Each controller's SELECT feeds its own coin slot. While START is held, A switches the frame rate display (in the band above the picture) on or off. Button 1 has a rapid fire setting, *Rapid Fire on B*, named after the NES controller's button.

**SELECT + START** opens the settings menu while the game keeps its state; in the carousel, **SELECT** alone does. With more than one game on the card, *Quit game* returns to the carousel of games. The menu also offers the screen mode (with or without scanlines) and the scanline type, *Tate mode* (Desert Breaker and Hammer Away only), the frame rate display, audio on/off, the button layout, rapid fire on B, the external audio output on boards that have one, the volume of the speaker or audio jack on the Fruit Jam, the Feather RP2350 with the TLV320DAC3100 and the Olimex RP2040-PICO-PC (a short tune plays while it is selected), the NeoPixel VU meter on the Fruit Jam, *Reset Game*, the controller test screen, [USB drive mode](#usb-drive-mode), BOOTSEL mode, the [theme, startup tune and button clicks](#graphical-menu) of the menu, *System info*, the overscan fix for the menus and the [DIP switches](#dip-switches) of the game. When started from pico-bootLoader, it also offers *Return to boot loader*. Changes are saved when the menu is closed, see [Graphical menu](#graphical-menu).

### Tate mode

The monitors of Desert Breaker and Hammer Away were turned on their side. With *Tate mode* off, the picture is shown upright in the middle of the screen. *Bottom left* and *Bottom right* show it full screen, for a monitor turned on its side: *Bottom left* for one turned clockwise, *Bottom right* for one turned the other way. The other games are horizontal; the setting is not shown for them.

### Flashing effects

Alien Storm, Clutch Hitter, D. D. Crew, Desert Breaker, Hammer Away, Laser Ghost and Wally wo Sagase! flash large parts of the picture, for example when a special weapon is used. By default the emulator detects this and holds the flashing part still, or softens it where that is not possible. The game itself is not changed. Set **Flashing** to **ON** in the settings menu to see the effects as in the arcade.

Shadow Dancer has a setting of its own, **Boss flash**, for the locomotive of stage 2-4 that flashes yellow and black. It is off by default.

Both settings apply at once, without restarting the game.

### DIP switches

While a game is running, the settings menu also lists its DIP switches, under a heading of their own. A changed switch restarts the game; the menu asks for confirmation first. **DEFAULT** selects MAME's defaults. The choices are kept per version of the game, in `/SAVES/SYSTEM18` on the SD card.

Every game has these:

| Setting | Choices |
| --- | --- |
| Coin A, Coin B | 1 coin 1 credit to 1 coin 6 credits, 2 coins 3 credits, 2 to 4 coins 1 credit, the mixed settings of the board (such as 2 coins 1 credit, 4 coins 3 credits), and free play (when both are set to it) |
| Demo sounds | Off, On |
| Credits to start (not in Bloxeed) | 1 credit, 2 credits |

And each game its own:

| Game | Setting | Choices |
| --- | --- | --- |
| Michael Jackson's Moonwalker | Lives | 2, 3 |
| | Player vitality | Low, High |
| | Difficulty | Easy, Normal, Hard, Hardest |
| Shadow Dancer | Lives | 2, 3, 4, 5 |
| | Difficulty | Easy, Normal, Hard, Hardest |
| | Time for a stage | 2:20, 2:40, 3:00, 3:30 |
| Alien Storm | Difficulty | Easiest to Special, in eight steps |
| Bloxeed | VS mode | No, Yes |
| | Lines per level | 2, 3, 4 |
| | Difficulty | Easy, Normal, Hard, Hardest |
| | High speed | Off, On |
| Clutch Hitter | Length of a game, for 1 player and for 2 players | Four settings each, in outs, minutes and credits |
| | Difficulty | Easiest, Easy, Normal, Hard |
| D. D. Crew | Start with | The start button, or the attack button |
| | Lives, at the start and after a continue | 2 and 2, 2 and 3, 3 and 3, 3 and 4 |
| | Difficulty | Easy, Normal, Hard, Hardest |
| Desert Breaker | Difficulty | Easy, Normal, Hard, Hardest |
| Hammer Away | Lives | 1, 2, 3, 5 |
| | Difficulty | Easy, Normal, Hard, Hardest |
| Laser Ghost | Continue | No, Yes |
| | Difficulty | Easiest to Special, in eight steps |
| Wally wo Sagase! | Difficulty | Easy, Normal, Hard, Hardest |

The switches for the kind of cabinet, such as the number of players and the coin chutes, are held at a cabinet for two players.

***

## Building from source

Requirements: the Raspberry Pi Pico SDK (`PICO_SDK_PATH`), Pico-PIO-USB (`PICO_PIO_USB_PATH`) for the configurations that use it, the `arm-none-eabi` toolchain and `picotool`.

```sh
git clone --recursive https://github.com/PicoPlus-devel/pico-system18.git
cd pico-system18
./bld.sh -c 8 -2        # one configuration: HW_CONFIG 8 (Fruit Jam)
./bld.sh -b -c 8 -2     # the same, built for pico-bootLoader (releases_bl/)
./buildAll.sh           # every supported configuration (releases/)
./bld.sh -h             # all options
```

Every configuration must be built with `-2` (RP2350). `EXTRA_CMAKE_ARGS=-DS18_FRAME_STATS=1` prints over the serial console, every five seconds, the frame rate, the time a frame takes per part (the 68000 and the 8751, the sound board, drawing), the time left before the display needs the next frame and the HDMI audio queue. The printout itself holds the first core for about two frames, which is heard as a short gap in the sound every five seconds; the normal build has none.

Generated files are checked in, so the build does not need Python. `s18/z80_ops.h`, the instruction loop of the Z80 core, comes from MAME's opcode list `s18/z80.lst` through `tools/z80gen.py`. `s18/musashi/m68kops.c` holds Musashi's 68000 opcode handlers with the dispatch tables of `tools/m68k_dispatch.py` in place of the jump table Musashi builds at run time; the script also marks the handlers the games run most (`s18/musashi/hot_handlers.txt`, from the host harness's `--profile`) for placement in SRAM:

```sh
cd /path/to/Musashi && gcc -o m68kmake m68kmake.c && ./m68kmake . m68k_in.c && cd -
tools/m68k_dispatch.py /path/to/Musashi/m68kops.c s18/musashi --hot s18/musashi/hot_handlers.txt
```

The built-in screensaver image (`DefaultSS444.c`, `DefaultSS555.c`) is made from Moonwalker's title screen by `tools/mkdefaultss.py`, and the screenshots of this README by `tools/screenshots.sh`; both take the pictures from your own ROM sets through the host harness. The pictures of the game carousel (`carousel_art.c`) are made from each game's title screen by `tools/carousel_frames.sh` with pico_shared's `tools/mkcarousel.py`, also from your own ROM sets. The picture of the splash screen (`splash_picture.h`) is made from `assets/SplashPicture.png` with pico_shared's `tools/mkpicture8.py`; its cabinet shows the picture of Moonwalker from the carousel. The moving picture on the cabinet's monitor is made by the same tool from frames of Moonwalker, captured with the host harness. `tools/mkupdateall.py` writes the sets into pico-bootLoader's `updateAll/updateAll.json` from the ROM table, `s18/s18_sets.c`.

### Host test harness

The emulated board in `s18/` is plain C without Pico dependencies, and also builds for Linux. `hosttest/build.sh` builds `hosttest/s18_host`, which runs the games on a PC with AddressSanitizer, writes frames as PPM and the sound as WAV, profiles the 68000 (`--profile`), or plays it live in a window with SDL2 (`--live`). Run it without arguments for its usage; the options are described at the top of `hosttest/s18_host.c`.

```sh
hosttest/build.sh
./hosttest/s18_host ~/roms/arcade mwalk 1200 200 out --wav out/mwalk.wav
./hosttest/s18_host ~/roms/arcade mwalk --live
```

***

## Credits and licence

- pico-system18, and the [pico_shared](https://github.com/PicoPlus-devel/pico_shared) framework it is built on: [Frank Hoedemakers](https://github.com/fhoedemakers), who also maintains the sister projects listed at the top of this README.
- System 18 driver, 315-5195 memory mapper, System 16 video and RF5C68: the MAME project, by Aaron Giles; RF5C68 also by Olivier Galibert. 315-5296 I/O chip: hap. 315-5313 video display processor: David Haywood. MSM6253 converter and uPD4701 counter: AJR and smf. Resistor networks: Couriersud. Z80 CPU core: Juergen Buchmueller and Andrei I. Holub, by way of pico-mooncresta, pico-galagino, pico-salamander, pico-ddragon, pico-rastan, pico-tmnt and pico-system16. MCS-51 CPU core: Steve Ellenoff, Manuel Abadia and Couriersud. These parts are under the BSD-3-Clause licence.
- YM3438 emulation: MAME's `fm2612.cpp` (MAME 0.229), by Jarek Burczynski and Tatsuyuki Satoh; GPL-2.0-or-later.
- 68000 CPU core: Musashi, by Karl Stenerud; MIT licence. By way of pico-salamander, pico-rastan, pico-tmnt and pico-system16.
- See [s18/LICENSE](s18/LICENSE) for which file comes from where.
- The menu, HDMI driver, PSRAM allocator, SD card and controller code in pico_shared are shared with the sister projects. HSTX video driver and I2S audio: [@fliperama86](https://github.com/fliperama86) and [@frenskefrens](https://github.com/fhoedemakers). (S)NES and Wii controller support: [@PaintYourDragon](https://github.com/PaintYourDragon) and [Adafruit](https://www.adafruit.com). Olimex RP2040-PICO-PC support: [DnCraptor](https://github.com/DnCraptor). Pico Computer 3 support: [javavi](https://github.com/javavi).
- The ROM loader, the drawing in bands, the sound board on the second core, the menu of sets and the host harness follow pico-system16, pico-tmnt, pico-rastan, pico-contra, pico-ddragon, pico-salamander, pico-1943 and pico-galagino.
- miniz (inflate and CRC32): Rich Geldreich and others; see the licence text in [third_party/miniz/miniz.c](third_party/miniz/miniz.c).
- updateAll, the ROM set installer included in the releases as `updateAll.exe`: [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader/tree/main/updateAll), under the GNU General Public License v3.0, built with miniz and cJSON (MIT licence). Its source is in that repository.

### Use of AI

The emulation core (the board's memory map, the I/O chip, the 8751 support, the video and the 315-5313 layer, the sound board and the graphics decoding), the board glue and the host harness were developed by Frank Hoedemakers with the help of [Anthropic Claude](https://www.anthropic.com/claude) (Opus 5.5).

### Licence

The project is distributed under the GNU General Public License v3.0; see [LICENSE](LICENSE).

The games are copyright 1989, 1990, 1991 and 1992 Sega; Bloxeed is also copyright 1989 Elorg, and *Where's Wally?* is copyright Martin Handford. Sega is a trademark of its rights holder; the names of the games and Michael Jackson are trademarks of their rights holders. This project is not affiliated with its rights holders or with the MAME project.
