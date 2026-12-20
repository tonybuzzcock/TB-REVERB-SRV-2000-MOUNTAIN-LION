# TB SRV-2000 (Mountain Lion VST)

A model of the **Roland SRV-2000 Digital Reverb** (1985) as a **VST 2.4, 64-bit Intel
plugin for Mac OS X 10.8.5** (Pro Tools 11 through Blue Cat PatchWork), for use as an
insert or on a send / return. Non-commercial, for personal use.

Built from the unit's Service Notes (analogue board and converter circuit, block diagram,
timing chart), its Owner's Manual (every parameter and the 32 factory memories) and the
In Tune review of October 1985. The gate-array DSP isn't documented ("hard to describe"
in the Service Notes), so the reverb itself is a behavioural model of what the manual
says each parameter does; the path around it follows the circuit.

The modern Mac version (CLAP / VST3 / AU) will live in `TB-REVERB-SRV-2000-2026-MAC`.

## The panel

The same frame as TB SDX-330: the 19" 1U face at half the width and twice the height
(1100 x 402), then the plugin strip. Black face, light lettering, the unit's orange INPUT
knob and blue BALANCE knob, its blue-green fluorescent display and green mode lamps. The
TB electronic logo is where the maker's badge was.

| Control | What it does |
|---|---|
| INPUT | -24 to +12 dB: how hard the reverb's converters are driven. The reverb is brought back by the same amount after them, so INPUT changes their headroom (and grit when pushed), not the reverb's level; the direct sound always passes at unity. 0 dB suits material peaking up to 0 dBFS |
| BALANCE | direct / reverb (a rear-panel knob on the unit): centre = both full, fully DIR = no reverb, fully REV = reverb only. Powers on fully REV (the mix on full) |
| LEVEL LEDs | +6 (red), +3 (yellow), 0, -3, -10, -20, -30: the higher of the converters' input and the reverb output. With INPUT at 0 dB a 0 dBFS peak lights +6, and the converters clip 8 dB above that (+14), as a real unit set up for a hot console |
| Display | six windows with their legends; the lamps show REVERB / NON LNR / DELAY, EQ and FURTHER (flashing while those displays are up). A dot at the lower right of window 1 means the settings differ from the stored memory. Opening the panel shows "** SRV 2000 **" for a moment |
| REVERB / NON LNR / DELAY | the mode. DELAY is the unit's hidden test program (Service Notes p.9) made a third mode |
| EQUALIZER | the EQ display: Shift 2 picks HI / MID / LOW, then 3 = Q, 4 = frequency, 5 = boost / cut |
| FURTHER LEVEL | the Further Level display (reverb mode): 2 RD, 3 A, 4 AT, 5 ED, 6 ER level. On the unit this needs a power-on button combination |
| ROOM SIMULATE | natural settings for the Reverb Selection; while lit only REV SEL and OUTPUT can be changed. Turning it off keeps its values, as on the unit |
| WRITE | press, choose 33-99 with Shift 1, press again; then type a name (up to 24 characters) and Return |
| INFINITE | infinite reverb (a footswitch jack on the unit): the reverb holds and new input isn't added |
| Shift Buttons 1-6 | rockers: top half up, bottom half down; hold to repeat (10 steps a second, 40 when pressed near the middle, the article's "two speeds"); also drag or scroll |
| BYPASS | fades to the dry input over about 10 ms, then passes it untouched. This plugin only, not the host's bypass, so PatchWork is unaffected; memories leave it alone |

Strip: **PARAMETERS** drops a drawer over the face with a knob for every parameter (both
EQs, all three modes); **ADD ON** (with INFINITE, the input is added on to the held
reverb, as the unit's Effect On/Off jack 1); **MONO / STEREO**, lit on the engaged side;
the readout shows the memory number and name.

**MONO / STEREO** (a plugin switch; it isn't stored in memories):
- **MONO, true mono**: one unit, wired as the hardware: left + right summed into its
  single input, its OUTPUT A (MONO) on both sides, the direct sound summed too. Left and
  right outputs are identical.
- **STEREO, true stereo** (the power-on setting): two units, one per side, each with its
  own reverb patterns. A left source's reverb comes out mostly on the left (that unit's
  CH A) with some on the right (its CH B, 4.4 dB lower), and the other way round, so the
  image is kept; a centred source gets a wide stereo reverb at the same level as MONO. The
  direct sound stays stereo. In DELAY mode each side keeps its own echoes.
Click the readout on a user memory to rename it; Esc keeps the old name.

Every parameter is automatable and saved with the session, so reopening a session brings
the plugin back exactly as it was left.

## Memories

- **1-32: the factory memories**, every value as printed in the manual's Example Settings
  (VOCAL I ... BACKWARDS REVERB). They're read only, so they're always there: the
  article's complaint that restoring the presets wipes your own sounds doesn't apply.
- **33-99: user memories**, written with WRITE and named. Unwritten ones hold a copy of
  the factory memories (33-64 and 65-96 = 1-32, 97-99 = 1-3).
- Every memory holds both modes' settings, both EQs, the Further Level, Room Simulate and
  the mode in use, as on the unit; the plugin adds the DELAY mode's settings.
- User memories are kept in `~/Library/Application Support/TB/TB SRV-2000/Memories.txt`,
  shared by every instance. The plugin powers on at memory 1, VOCAL I.

## The model

```
in -+-> direct (never digitised, unity) ----------------------------------- x BALANCE --+
    +-> x INPUT -> LPF1 10.25 kHz -> pre-emphasis -> 16-bit A/D at 24.88 kHz              +-> A / B
              -> 3-band EQ -> reverb | non-linear | delay -> CH A, CH B -> x OUTPUT
              -> 16-bit D/A -> S/H -> de-emphasis -> LPF2 / LPF3 10.25 kHz ------- x BALANCE
```

From the Service Notes:
- **Sample rate 24.876 kHz** (40.2 us per sample, timing chart) and 10.25 kHz anti-alias
  and reconstruction filters, so the reverb stops at about 10 kHz, as the spec's 30 Hz -
  10 kHz reverb response. The direct sound keeps its full bandwidth.
- **Pre-emphasis** x1.77 at 1 kHz, x3.66 at 10 kHz (a 603 Hz zero and 2260 Hz pole), undone
  after the D/A: bright input clips the converter sooner, as on the unit.
- **16-bit** converters; the D/A's sample-and-hold droop (-2.4 dB at 10 kHz).
- Two reverb outputs, CH A and CH B, from one input (STEREO runs a second unit for the
  right side).
- The **BALANCE** pot is a dual-gang balance type (each side full over its own half).
- Changing the Reverb Selection or mode mutes the reverb for an instant, as the manual says.

The reverb (from the manual's descriptions):
- **Reverb mode**: early reflections from the direct sound on, then the later
  reverberation after PRE DELAY (0-160 ms). A 16-line feedback delay network sized by the
  Reverb Selection (the cube's side in metres: R0.3 to R37, H15 to H37; plates P-A, P-B),
  dense diffusion for rooms, lighter for halls, short and bright for plates (P-B
  stronger). REV TIME is the 60 dB decay below 40 Hz (0.1-99 s, held within each
  selection's limits); HF DAMP sets the 8 kHz reverb time to REV TIME x HF DAMP.
- **Further Level**: RD = density of the later reverberation; ED = number of early
  reflections (4 to 40); A and AT = the level and length of the reflections' opening
  "attack"; ER level 0-99.
- **Non-linear mode** (gate reverb): a dense reverb that's cut off at PRE DELAY (0-120 ms)
  + GATE TIME (10-450 ms). A positive REV TIME dies 60 dB in that time; a negative one
  (-0.9 to -0.1) builds up instead (backwards reverb). No early reflections.
- **Delay mode**: one delay of 10-450 ms with 0-120% feedback (above 100% it runs away
  and saturates at full scale, as digital feedback does). It uses the non-linear EQ, as
  the test program.
- **3-band EQ** on the reverb only (not the direct sound): LOW shelving 40 Hz - 1 kHz, MID
  and HI peaking 250 Hz / 800 Hz - 9.99 kHz with Q 0.2-9.0, all +12 to -24 dB.
- **OUTPUT** 0-99 sets the reverb's level; 60 is unity (the Service Notes' test).

### Estimates (not fixed by the documents)

- Network size: mean delay = side / 343 m/s x 0.55 (rooms) or x 0.75 (halls); plates 21 /
  27 ms; 16 lines over a 3:1 range.
- Diffusion: rooms 0.50 + 0.035 x RD, halls 0.38 + 0.035 x RD, plates 0.60 + 0.025 x RD.
- Early reflections: spread over 1.4 ms (rooms) or 2.0 ms (halls) per metre of the cube,
  8 ms for plates; the attack is AT x 10% (+5%) of that window at a level of 0.1 + 0.9 x
  A / 9; low-passed at 2.5 kHz + 7.5 kHz x HF DAMP.
- How the DAW's level meets the unit's: 0 dBFS = the +6 LED, 8 dB under the converters'
  clip point.
- Levels: the later reverb's level falls by half as many dB as a fixed input would rise
  for reverb times over 2 s; plate B +2.6 dB; plates +3 dB above 3.5 kHz.
- Non-linear: 128 taps per side over the gate, after three short diffusers.
- STEREO: the far side gets 0.6 (-4.4 dB) of each unit's other output; the second unit's
  delay lines are up to 3.7% different and its patterns its own.
- Room Simulate: halls PRE DELAY = side (ms), REV TIME = 0.085 x side; rooms 0.9 x side,
  0.3 + 0.05 x side; HF DAMP 0.53 / 0.60; Further Level as the factory memories use for
  each kind of room (halls 5 1 8 3 30, large rooms 7 6 2 6 40, small rooms 7 7 2 7 40,
  plates 7 3 5 6 30). The EQ is left as it is (and locked).
- The LED steps between 0 and -10 (-3) aren't legible in the manual.

Not modelled: MIDI, Copy (writing to another memory does the same), the +4 / -20 dB level
switch, the Effect On/Off and Preset Up/Down jacks, the 6-second power-on mute.

## Install

Actions -> latest run -> Artifacts -> `TB-REVERB-SRV-2000-mountain-lion-vst` -> download,
unzip twice, copy `TB SRV-2000.vst` to `/Library/Audio/Plug-Ins/VST/`, rescan in
PatchWork.

## Building and testing

- `make -C Tests run vst-run` (Linux or Mac): memory store, DSP tests (parameter table,
  all 32 memories, converter path, reverb time, HF damp, pre delay, selection limits,
  Room Simulate, gate, reverse, delay, INFINITE / ADD ON, balance, meter, stability, sample
  rates, automation, CPU, demo renders) and a mini VST host test. `make -C Tests asan`
  runs them under the sanitizers.
- `scripts/build_vst_mac.sh` builds the bundle on macOS and checks it declares 10.8.5 and
  links only 10.8-era libraries.
- GitHub Actions builds on `macos-15-intel`, loads the bundle, opens the panel offscreen and
  drives its controls, and publishes the screenshots to the `gui-preview` branch.

Plain C++98 DSP, no allocation while processing, no latency. About 1-2% of one core.
