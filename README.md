# TriFlash Skin

A skin for the Radtel RT-950 Pro with the CEC Dock firmware by KD8CEC.

The three VFOs A, B and C in equal rows, one under the other. Each row shows frequency, band, mode, width, squelch, step,
signal, shift and tone. Selected row = theme color, green = receiving, red = transmitting.

## First steps

1. Turn it on: Apps > TriFlash Skin > MENU
2. To listen on C too: Setup > Radio > VFO Count > 3 (A B C)
3. To see digital call signs: Setup > CW & Digital > DV Detect > ON

## Change the colors (10 themes)

1. MENU > Setup > Skin & Layout > Colors
2. Press < or > : the screen changes at once
3. EXIT to leave. Your choice is saved. `#` goes back to the first theme.

Themes: Ice blue, Night & yellow, Radar green, Amber, Neon violet, Fire orange, Turquoise, Silver, Pink, Daylight.

## Keys

- EXIT: next page (RADIO, SCOPE, INFO)
- < and > pick a tile, UP / DOWN change it
- MENU: icon menu with your apps, and Setup with the settings of the radio
- PTT: talks on the selected row. **Transmitting needs an amateur radio licence.**

Back to the old look: Apps > Basic Skin > MENU

## Build

Needs the CEC Dock SDK (https://github.com/phdlee/RT950-DockSDK) and the Arm GNU toolchain. Set the path of the SDK in the last
line of the `Makefile`, then run `make`: the package is `build/triflash.cpk`. Test: `docktest.py test.json`.

## Licence

GNU General Public License version 3, see `LICENSE`. The digits use the font Barlow Semi Condensed (SIL Open Font License,
see `fonts/OFL-BarlowSemiCondensed.txt`).

IZ8UYT Sandro
