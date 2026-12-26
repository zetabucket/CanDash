# Fuse I²t strip

> **Indicator only.** The fuse is the protection. This strip is an estimate of how hard the fuse is being worked. It is fed by 10 Hz current samples, so it misses peaks shorter than about 100 ms. It knows nothing about the fuse's real temperature, ambient, ageing or earlier overloads. Nothing may depend on it.

The Drive page shows **FUSE I2T** under the power bar: the estimated heat in the main HV fuse as a percentage of its predicted melt point. While the current would melt the fuse if it held, it also shows **MELT n s**.

| Colour | Heat |
|---|---|
| Green | under 50 % |
| Amber | 50 to 80 % |
| Flashing red | 80 % and over |
| `---` | pack current (`idc`) stale. The estimate is frozen. |

## Fuse: Littelfuse 30EV200
From the 30EV datasheet: 200 A, 500 V DC, 30 kA breaking, typical melting I²t 32,000 A²s, 0.41 mΩ. Minimum melting time: 200 % In 1 s, 300 % 0.2 s, 500 % 0.05 s. At 100 % it carries current for at least 4 h. Continuous derating is 160 A at 25 °C.

## Model (`dashcore/fuse_model.cpp`)
Three thermal nodes (element, element and filler, body and terminals) driven by (I / 200 A)². Melt is predicted when their sum reaches 1. The constants are fitted so that every predicted melt time falls inside the datasheet minimum curve, so the estimate errs early:

| Current | Model melts at | Datasheet minimum |
|---|---|---|
| 205 A | about 550 s | |
| 220 A | about 160 s | |
| 400 A | 0.84 s | 1 s |
| 600 A | 0.18 s | 0.2 s |
| 1000 A | 0.036 s | 0.05 s |
| short pulse | 29,100 A²s | 32,000 A²s typical |

At or below 200 A it never reaches 100 %. Steady current settles at (I / 200 A)², so 100 A reads 25 % and 160 A reads 64 %. Pack current is always polled at 10 Hz for this, whatever page is showing.

## Sizing note
At 300 kW the pack current is about 600 to 800 A, depending on pack voltage. The model melts a 30EV200 in 0.2 s or less at that current, and the real fuse's minimum is 0.05 to 0.2 s. Check that this fuse is in the circuit you think it is, and that the inverter's current limit and the fuse rating agree.
