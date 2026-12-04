# Peaks: chaotic attractor function

The attractor function turns Peaks into a pair of chaotic modulation sources.
It simulates one of four strange attractors (Lorenz, Rossler, Halvorsen and
Thomas) and outputs two of its variables as smooth, never-repeating (or, at
some knob 4 settings, slowly repeating) control voltages.

## Selecting the function

The attractor function is the last function on the **extended LFO page**:

1. Long-press **Function** (more than 0.6 s) to move to the next page of
   functions: basic → extended envelopes → **extended LFOs** → extended tap
   functions → extended drums → basic.
2. On the extended LFO page, short-press **Function** to step through the
   functions: FM LFO → random FM LFO → WSM LFO → random WSM LFO → PLO →
   **attractors** → FM LFO...

On the extended LFO page, the function LEDs alternate between the page
pattern (second LED) and the function pattern. For the attractors, the
function pattern is **all four LEDs lit**.

## Outputs

| Output | Lorenz | Rossler | Halvorsen | Thomas |
|---|---|---|---|---|
| Channel 1 | x | x | View of the attractor along its symmetry axis, horizontal | x |
| Channel 2 | z | y | Same view, vertical (90° further around) | y |

- Every attractor and knob 4 setting is scaled to about ±93% of the full
  output range, and centred on zero.
- The outputs are smooth: the simulation runs every 4 samples, with linear
  interpolation in between.
- A rising edge on a channel's **gate input** (or a press of its gate
  button) restarts that channel's attractor from the same initial point, so
  the output that follows is exactly the same every time.

## Controls

### Twin mode (default) and expert mode

In twin mode, the four knobs control both channels. In expert mode (long-press
**Twin mode**, then short-press it to choose the channel), each channel has
its own four knobs.

| Knob | Action |
|---|---|
| 1 | **Rate**: same curve as the standard LFO, 0.031 Hz to 160 Hz (see [Frequency ranges](#frequency-ranges)). |
| 2 | **Attractor**: 0–25% Lorenz, 25–50% Rossler, 50–75% Halvorsen, 75–100% Thomas. Changing attractor restarts it. |
| 3 | **Level**: output amplitude, from silent (fully left) to full (fully right). |
| 4 | **Order → chaos**: from the simplest repeating pattern (fully left) to full chaos (fully right). See [Knob 4](#knob-4-order-to-chaos). |

In twin mode, the two channels compute the same trajectory, so channel 2 is
the companion of channel 1 (for example Lorenz x and z). Each channel is
restarted by its own gate input: to keep both outputs on the same
trajectory, send the same gate to both inputs.

### Split mode

Short-press **Twin mode** to switch between twin and split mode. In split
mode, each channel has its own attractor, controlled by two knobs:

| Knob | Action |
|---|---|
| 1 | Channel 1 rate |
| 2 | Channel 1 attractor |
| 3 | Channel 2 rate |
| 4 | Channel 2 attractor |

The level is full, and knob 4 is set fully right (full chaos) for both
channels. Channel 1 outputs its attractor's channel 1 variable, channel 2
its attractor's channel 2 variable (see [Outputs](#outputs)).

## Frequency ranges

Knob 1 follows the standard LFO's exponential curve. A chaotic signal has no
single frequency: the rates below are the average number of peaks per
second on channel 1. Individual cycles vary around it.

| Knob 1 | LFO frequency | Lorenz, Halvorsen, Thomas | Rossler |
|---|---|---|---|
| 0% | 0.031 Hz (one cycle every 32 s) | 0.031 Hz | 0.031 Hz |
| 10% | 0.073 Hz | 0.073 Hz | 0.073 Hz |
| 20% | 0.17 Hz | 0.17 Hz | 0.17 Hz |
| 30% | 0.41 Hz | 0.41 Hz | 0.41 Hz |
| 40% | 0.95 Hz | 0.95 Hz | 0.95 Hz |
| 50% | 2.2 Hz | 2.2 Hz | 2.2 Hz |
| 60% | 5.3 Hz | 5.3 Hz | 5.3 Hz |
| 70% | 12 Hz | 12 Hz | 12 Hz |
| 80% | 29 Hz | 29 Hz | 29 Hz |
| 84% | 41 Hz | 41 Hz | 41 Hz (its maximum) |
| 90% | 68 Hz | 68 Hz | 41 Hz |
| 100% | 160 Hz | 160 Hz | 41 Hz |

Rossler levels off at about **41 Hz** from about 84% of knob 1: beyond that,
its simulation would no longer be accurate.

The rate also depends a little on knob 4, because the number of peaks per
loop changes with the pattern:

| Attractor | Rate across knob 4, relative to the table |
|---|---|
| Lorenz | 0.7× in the leftmost ~15% (lobes alternate on every loop: one channel 1 peak per 2 loops), 0.88–1.04× elsewhere |
| Rossler | 0.98–1.01× |
| Halvorsen | 0.63–0.8× in the leftmost ~20%, 0.9–1.05× elsewhere |
| Thomas | 0.75–1.3×, varying with the pattern |

## Knob 4: order to chaos

On every attractor, knob 4 goes from a simple repeating pattern (fully left)
to full chaos (fully right). In between, chaos is interrupted by *periodic
windows*: narrow settings where the output settles into a repeating pattern.

### Lorenz (ρ from 250 down to 28, exponential)

| Knob 4 | ρ | Behaviour |
|---|---|---|
| 0–4% | 250–230 | Simple symmetric cycle: one loop in each lobe |
| 4–15% | 230–180 | Lobes alternate on every loop, irregular heights |
| 15–19% | 180–166 | Chaos, nearly always alternating lobes |
| 19–24% | 166–147 | Periodic: 2 loops in each lobe |
| 24–44% | 147–95 | Chaos, switching lobes after 1–2 loops; windows at ~31% and ~42% |
| 44–65% | 95–60 | Chaos, switching lobes after 1–4 loops |
| 65–100% | 60–28 | Classic Lorenz: stays of up to ~15 loops in a lobe |

In the left part of knob 4, the first swing after a restart (gate or
attractor change) overshoots and clips briefly. A quick turn of knob 4 can
do the same.

### Rossler (c from 2.5 to 7.5)

| Knob 4 | c | Behaviour |
|---|---|---|
| 0–6% | 2.5–2.8 | Single loop (sine-like) |
| 6–28% | 2.8–3.9 | 2-peak pattern |
| 28–34% | 3.9–4.2 | 4-peak pattern |
| 34–53% | 4.2–5.15 | Chaos, with a 7–8-peak window near 38–41% |
| ~55% | 5.25 | 3-peak window |
| ~58% | 5.4 | 6-peak window |
| 60–100% | 5.5–7.5 | Chaos, with narrow windows near 65% and 86% |

### Halvorsen (a from 2.2 down to 1.3)

| Knob 4 | a | Behaviour |
|---|---|---|
| 0–40% | 2.2–1.85 | 3- to 5-peak patterns (mostly 3) |
| 40–67% | 1.85–1.6 | 6- to 7-peak patterns |
| 67–72% | 1.6–1.55 | Transition |
| 72–100% | 1.55–1.3 | Chaos, with narrow windows near 78%, 92% and 98% |

The size of the attractor changes little, so the level stays about the
same across knob 4.

### Thomas (b from 0.175 down to 0.05)

| Knob 4 | b | Behaviour |
|---|---|---|
| 0–12% | 0.175–0.16 | 3-peak pattern |
| 12–52% | 0.16–0.11 | Chaotic bands and periodic windows |
| 52–60% | 0.11–0.10 | Transition |
| 60–100% | 0.10–0.05 | Chaotic random walk across a lattice of cells: wandering, with no fixed centre |

A few windows (near 38% and 82%) are confined to one lattice cell and come
out offset from zero.
