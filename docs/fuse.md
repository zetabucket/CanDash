# Fuse I²t strip

> **Indicator only.** The fuse is the protection. This strip is an estimate of how hard the fuse is being worked. It is fed by 10 Hz current samples, so it misses peaks shorter than about 100 ms. It knows nothing about the fuse's real temperature, ambient, ageing or earlier overloads. Nothing may depend on it.

The Drive page shows **FUSE I2T** under the power bar: the estimated heat in the main HV fuse as a percentage of its predicted melt point. While the current would melt the fuse if it held, it also shows **MELT n s**.

| Colour | Heat |
|---|---|
| Green | under 50 % |
| Amber | 50 to 80 % |
| Flashing red | 80 % and over |
| `---` | pack current (`idc`) stale. The estimate is frozen. |

## Fuse: Littelfuse 30EV300 (30EV300.ZXBDM)
From the 30EV datasheet: 300 A, 500 V DC, 30 kA breaking, typical melting I²t 101,000 A²s, 0.27 mΩ. Continuous derating is 240 A at 25 °C and 227 A at 65 °C. The series-wide minimum melting times are 1 s at 200 % In, 0.2 s at 300 % and 0.05 s at 500 %. At 100 % it carries current for at least 4 h.

## Model (`dashcore/fuse_model.cpp`)
Three thermal nodes (element, element and filler, body and terminals) driven by (I / 300 A)². Melt is predicted when their sum reaches 1. The constants are fitted so that every predicted melt time falls inside the datasheet minimum curve, so the estimate errs early:

| Current | Model melts at | Datasheet minimum |
|---|---|---|
| 310 A | about 470 s | |
| 330 A | about 160 s | |
| 600 A | 0.85 s | 1 s |
| 900 A | 0.17 s | 0.2 s |
| 1500 A | 0.046 s | 0.05 s |
| short pulse | 91,900 A²s | 101,000 A²s typical |

At or below 300 A it never reaches 100 %. Steady current settles at (I / 300 A)², so 150 A reads 25 % and 240 A reads 64 %. Pack current is always polled at 10 Hz for this, whatever page is showing.

A 30EV200 preset (`kFuse30EV200`) is also in the code. To change fuses, point `kMainFuse` in `fuse_model.h` at another preset.

## Sizing note
At 300 kW the pack current is about 600 to 800 A, depending on pack voltage. The real fuse can melt in 1 s at 600 A, and in roughly 0.3 s at 800 A, at its minimum. Full power is fine as short bursts, but holding it for more than about a second will eat into the fuse. The strip's MELT readout is there to show that. Check that the inverter's current limit and the fuse rating agree.
