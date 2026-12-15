# Scenario4-Group-21

**UCL MPHY0010 – "Regaining Control" scenario**

We are building a **surface EMG (sEMG) controlled computer mouse** for a user without a hand.
Isometric contractions of the forearm and upper-arm muscles are picked up with surface electrodes,
amplified and turned into an envelope by an analogue circuit, then read by an **Arduino Leonardo**,
which acts as a USB mouse.

## Planned channels

| Channel | Muscle group | Arduino pin | Action |
|---|---|---|---|
| 1 | Forearm flexors | A0 | Click (Demo 1) |
| 2 | Forearm extensors | A1 | Second direction (Demo 2) |
| 3 | Biceps | A2 | Short = click, long = toggle X/Y axis (Demo 3) |

## Repository layout

```
arduino/      Arduino sketches (each .ino sits in a folder with the same name – Arduino IDE needs this)
  emg_step2_plot/   read A0 and show the envelope in Serial Plotter
  emg_click/        Demo 1: one contraction = one mouse click (calibration + hysteresis)
  README_zh.md      step-by-step lab guide for the sketches (Chinese)
game/         Go / No-Go click test web page used to measure click performance
data/         CSV files exported from test sessions
figures/      plots and photos for the report / portfolio
circuit/      circuit diagrams (one EMG channel, v2)
docs/         risk register, notes and other documents
```

## How to run

**Arduino sketches**
1. Open the `.ino` file in Arduino IDE, choose *Tools → Board → Arduino Leonardo* and the right port, then *Upload*.
2. Open *Serial Monitor* or *Serial Plotter* at **115200 baud**.
3. `emg_click` starts with `DRY_RUN = true` (prints `CLICK`, never moves the mouse).
   With `DRY_RUN = false` the mouse only works while **pin 2 is wired to GND** – pull the wire out to stop it at once.
4. ⚠ Check with an oscilloscope that the envelope going into A0 stays between **0 V and 5 V** before connecting it.

**Go / No-Go test**
Open `game/gonogo.html` in any browser (double-click it). Click only on green targets, not red ones.
Results can be copied as CSV and saved in `data/`.

## Team

Group 21 – add your name here:
- Tinacy Xiong (@Tinacyyyy)
- Angela Zhang (@zhuayu714-glitch)
- Suhan Qian (@woooo77)
