# pico-system18

**v1.0** is the first release: ten arcade games of Sega's System 18 board, among them Michael Jackson's Moonwalker, Shadow Dancer and Alien Storm, on RP2350 boards with PSRAM, on an HDMI monitor or the Fruit Jam Touch Deck.

An emulator of ten arcade games of Sega's System 18 board (1989-1992) for RP2350 boards with PSRAM and HDMI output. Besides HDMI, LCD screens are supported, starting with the Fruit Jam Touch Deck.

# General Info

[Binaries for each configuration are at the end of this page](#downloads___).

[See the readme for the supported boards, the game data and the controls](https://github.com/PicoPlus-devel/pico-system18#readme)

> [!IMPORTANT]
> An **RP2350** board with HSTX video output **and PSRAM** is required: the Adafruit Fruit Jam, a Pimoroni Pico Plus 2, the Adafruit Metro RP2350 with PSRAM, the Murmulator M2, the Adafruit Feather RP2350 with HSTX port and PSRAM, the Olimex RP2040-PICO-PC with a Pico Plus 2, the Pico Computer 3 or the PCB for the Waveshare RP2350-PiZero with PSRAM fitted. The original RP2040 (Pico 1) and boards without PSRAM, such as the Raspberry Pi Pico 2, are not supported.

# Changelog

## v1.0

<img src="https://github.com/PicoPlus-devel/pico-system18/raw/main/docs/screenshots/menu.png" alt="The splash screen, the game list, the settings over a running game and the list with another game selected">

- First release, with ten games: *Michael Jackson's Moonwalker*, *Shadow Dancer*, *Alien Storm*, *Bloxeed*, *Clutch Hitter*, *D. D. Crew*, *Desert Breaker*, *Hammer Away*, *Laser Ghost* and *Wally wo Sagase!*. See [Game data](https://github.com/PicoPlus-devel/pico-system18#game-data) in the readme for the files that are needed.
- With more than one game on the SD card, a carousel lets you choose.
- A graphical menu: a splash screen with a short 8-bit tune, a list of the games, and settings that open over the running game, in three color themes. See [Graphical menu](https://github.com/PicoPlus-devel/pico-system18#graphical-menu).
- Two players, each with a controller. In Laser Ghost the D-pad moves a sight in place of the cabinet's gun, and in Wally wo Sagase! it replaces the trackball.
- Strongly flashing effects are softened by default, because they can trigger seizures in people with photosensitive epilepsy. The setting *Flashing* shows them as in the arcade.
- Desert Breaker and Hammer Away are shown upright, or full screen on a monitor turned on its side with *Tate mode*.
- The games run at 60 Hz, which is 4.8% faster than the arcade board. In the busiest scenes of some games, such as Alien Storm and Laser Ghost, not every picture is drawn; the speed of the game and its sound do not change.
- The DIP switches can be changed in the settings menu. A change restarts the game; the menu asks first.
- There are no save states, and a high score is kept only until the board is reset or switched off.
- *updateAll.exe*, a program for Windows that is included in this release, installs the games' ROM sets on the SD card. The sets themselves are not included.
- Tested on the Adafruit Fruit Jam, with a monitor and with the Touch Deck. The other boards have not been tested yet.

<a name="downloads___"></a>
## Downloads by configuration

The ROM set installer for Windows: [updateAll.exe](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/updateAll.exe)

Binaries for each configuration are listed below. Only RP2350-based boards with HSTX video output and PSRAM are supported.

Wiring and assembly are the same as for the NES emulator; see the [pico-infonesPlus documentation](https://github.com/PicoPlus-devel/pico-infonesPlus#setup) for the RP2350 boards listed below.

### Standalone boards

| Board | Binary |
|:--|:--|
| Adafruit Metro RP2350 with PSRAM | [picoSystem18_AdafruitMetroRP2350_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitMetroRP2350_arm.uf2) |
| Adafruit Fruit Jam | [picoSystem18_AdafruitFruitJam_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitFruitJam_arm_piousb.uf2) |
| Adafruit Fruit Jam with the Fruit Jam Touch Deck | [picoSystem18_AdafruitFruitJamTouchDeck_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitFruitJamTouchDeck_arm_piousb.uf2) |
| Adafruit Feather RP2350 with TLV320DAC3100 | [picoSystem18_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2) |

### Breadboard

| Board | Binary |
|:--|:--|
| Pimoroni Pico Plus 2 (a Raspberry Pi Pico 2 has no PSRAM) | [picoSystem18_AdafruitDVISD_pico2_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitDVISD_pico2_arm.uf2) |

### PicoNES PCB (PCB required)

| Board | Binary |
|:--|:--|
| Pimoroni Pico Plus 2 (a Raspberry Pi Pico 2 has no PSRAM) | [picoSystem18_AdafruitDVISD_pico2_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_AdafruitDVISD_pico2_arm.uf2) |

PCB: [pico_nesPCB_v2.6.zip](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/latest/download/pico_nesPCB_v2.6.zip). [Readme](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-raspberry-pi-pico-or-pico-2-and-pimoroni-pico-plus-2)

3D-printed case: [thingiverse.com/thing:6689537](https://www.thingiverse.com/thing:6689537). When the board is fitted on male headers, use the latest top cover; the older covers assume a Pico soldered flat and leave no room for the USB cable.

### Murmulator M2

| Board | Binary |
|:--|:--|
| Murmulator M2 | [picoSystem18_MurmulatorM2_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_MurmulatorM2_arm.uf2) |

### Olimex RP2040-PICO-PC

| Board | Binary |
|:--|:--|
| Olimex RP2040-PICO-PC with a Pimoroni Pico Plus 2 | [picoSystem18_OlimexPicoPC_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_OlimexPicoPC_arm.uf2) |

### Pico Computer 3

For more info about the Pico Computer 3 see https://github.com/UKTailwind/Pico-Computer-3

| Board | Binary |
|:--|:--|
| Pico Computer 3 (PC3) | [picoSystem18_PicoComputer3_arm.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_PicoComputer3_arm.uf2) |

### PCB Waveshare RP2350-PiZero

For more info about this PCB, designed by Liu Szuping, see [PCB with Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero). The PCB design is not yet available.

| Board | Binary |
|:--|:--|
| Waveshare RP2350-PiZero with PSRAM (*) | [picoSystem18_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2](https://github.com/PicoPlus-devel/pico-system18/releases/latest/download/picoSystem18_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2) |

This binary is only for the RP2350-PiZero on this PCB. A PSRAM chip has to be soldered onto the board.

(*) If its flash chip is not a Winbond, apply the [flash_config fix](https://github.com/PicoPlus-devel/pico-infonesPlus#psram-with-a-non-winbond-flash-chip) before flashing the emulator.
