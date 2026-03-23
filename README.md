# Variable Breakpoint Synth

A JUCE modular synth built around four diode-style function generators, a characterful pingable filter, two ring modulators, two smooth random generators, and two stepped random generators.

## Core idea

Each voice owns four independent function generators with:

- rise time
- fall time
- breakpoint level
- rise curve
- fall curve
- modulation depth
- cycle mode
- normal output
- inverted output
- end-of-rise trigger pulse
- end-of-fall trigger pulse
- end-of-cycle trigger pulse

Additional modules per voice:

- a Serge-like resonant filter with ping excitation and nonlinear drive
- two audio-rate ring modulators
- two smooth random generators
- two stepped random generators

Patch system:

- the editor includes a patchbay with source jacks on the left and destination jacks on the right
- drag from a source jack to a destination jack to create a patch cable
- click a cable to edit its bipolar amount
- remove the selected cable with the `Remove Cable` button
- patch cables are saved with the plugin state

Default patching normals the synth into a playable voice:

- FG1 -> amplitude
- FG2 -> pitch
- FG3 -> filter cutoff
- FG4 -> oscillator shape
- smooth and stepped generators animate the ring mods and filter
- trigger outputs ping the filter and re-clock modulation

The voice uses a simple blended oscillator feeding a resonant two-stage low-pass section, so the generator behaviour is immediately audible while we refine the synth architecture.

## Build

This project expects JUCE either:

- checked out inside `./JUCE`
- or available via the `JUCE_DIR` environment variable

Example:

```bash
cmake -S . -B build
cmake --build build
```

## Next steps

- add patch-cable snapping, cable labels, and trigger LEDs
- add more source and destination jacks, including audio I/O and comparator outputs
- add osc sync, wavefolder, and a more elaborate dual-filter topology
- add preset patch templates for self-cycling, percussive, and chaotic behaviours
