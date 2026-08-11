# Vonck Waves Synthesizer

Vonck Waves is the standalone Pico 2 instrument built from the experimental
three-lane and SAM work. It is not Pocket SCION firmware: it targets a Pico 2
on a Pico Omnibus with the Pimoroni Audio Pack and Pico Display Pack.

## Playing model

There are 32 flat instruments rather than banks and patches. Each instrument
is a complete bass/percussion, pad, lead, shared-effects and optional speech
composition with a narrative identity such as **Rough Sea**, **Optimistic
Dreams**, **Glass Garden**, or **Edge of Signal**.

Four named macros are the performance interface. Their endpoints describe a
musical direction, not a single DSP parameter. A macro can move filter,
oscillator morph, wavetable position, modulation, rhythm density, ratchets,
space and speech behaviour together. Slow authored motion and sensor motion
move around the knob value; the knob remains the bias rather than being
overwritten.

Program Change 0–31 selects an instrument. CC20–23 set its four macros.
Outgoing Program Change and macro CCs mirror local changes.

## Wavetable path

Both oscillators in all three PRA32-U lanes can select the Vonck wavetable
waveform. The active table has 16 frames of 256 samples plus a wrap sample.
Adjacent frames and adjacent samples are interpolated. Sixteen factory table
families are generated deterministically at boot; slots 16–31 are reserved for
user tables in the protocol/editor schema.

The bass and lead remain dry sources feeding the pad engine, whose chorus and
delay process the shared mix. SAM speech is summed before that shared effects
stage.

## Hardware controls

The complete assembly is mounted 180 degrees. The ST7789 scan direction and
the Display Pack A/B/X/Y GPIO mapping are both reversed in firmware.

- A/B: select one of the four macros
- X/Y: increase/decrease the selected macro; hold repeats
- Hold A: select the next instrument
- Hold B: select the previous instrument

The animation is the complete on-device interface—there is no menu screen.
Instrument changes briefly place the instrument name inside its scene. Macro
selection and editing show the macro name, current value and a value bar while
the scene continues moving. Instrument identity selects one of 32 renderer
profiles and fixes its topology and palette; macros, lane activity, sensor
expression, envelopes, LFO and ratchets animate it. Spoken words are composited
over the live scene one word at a time.

Macro values 0–127 cover the deliberately designed musical range. They can be
pulled down to −127 as an intentional underdrive zone or pushed onward to 255
as an overdrive zone. Both extremes continue the same synthesis, rhythm and
motion routes rather than selecting unrelated parameters. Underdrive strips
away density, brightness and motion beyond the authored calm endpoint; its
display scene folds inward and develops erased bands. Overdrive exaggerates
those routes while the display responds with overshooting meters, displaced
scan lines, extra rays and torn contours. Standard MIDI CC remains valid
7-bit MIDI and therefore reports underdrive as 0 and overdrive as 127; the
browser editor and front-panel controls retain the complete −127…255 value.

Extended-range animation is not a single global effect. The instrument and
the macro furthest outside the authored range choose among scan tearing,
contour echoes, branching fractures, orbital overload, erased folds,
imploding contours, granular dissolution, and horizon collapse.

## Authored percussion

Percussion is an optional hybrid role, not a global drum layer. Instruments
whose theme supports it alternate selected low-lane events between bass and
one of five authored families: organic, impact, metallic, pulse, or broken.
The main bass anchors are deliberately favoured on strong downbeats.

- Activity changes the probability of a percussive event.
- Character moves its tone.
- Atmosphere changes its decay.
- Detail changes noise, transient variation, and ratchet response.

Dreamlike and spacious instruments without a fitting percussive identity
remain bass-only. The percussion families use the existing editable kick,
tom, snare, closed/open hat, clap, rim/wood, and metallic-shaker articulation
parameters rather than a separate sample layer.

The former banks remain source material for the 32 instruments. Their authored
envelopes are preserved exactly at a neutral macro value—there is no imposed
amplitude or gate floor. Macro motion changes envelope timing—amplitude and
filter-envelope attack/decay/release—plus a deliberately shallow amplitude
sustain route for the atmosphere/space direction. It does not raise amplitude
gain, filter-envelope sustain, or the filter-envelope-to-amplitude amount.
This lets a transient source be lengthened or softened without turning the
macro into a volume control.

## Voice characters

The SAM layer has a ten-character library: Natural, Elf, Robot, Stuffy, Old,
Alien, Giant, Radio, Whisper and Child. Every instrument is deliberately
assigned a fitting starting character, then receives a very small variation
in speed, pitch, mouth and throat resonance so instruments sharing an
archetype do not become identical. Character-specific motion chance and depth
provide occasional variation between phrases. These values remain ordinary
editable voice parameters; the browser editor exposes the same ten characters
as one-click starting presets.

SAM output is globally attenuated by 30% to preserve mix headroom. At startup,
the former three-lane chord is replaced by the short Alien-character call
“We come in waves,” which avoids the harsh simultaneous oscillator transient
while the engines settle. The Audio Pack's I²S pins are driven low at the
earliest firmware entry point instead of floating during table generation.
DMA is primed before clocks start and the DAC receives 256 ms of explicit
digital silence. The call is then scheduled two seconds after active synthesis
begins, once I²S, both synthesis cores and display DMA are running steadily,
and its first 20 ms are faded in. SAM production and playback are capped at
twelve seconds per phrase, with a two-second stalled-output watchdog, so
malformed phoneme sequences cannot leave a vowel or word fragment repeating
indefinitely.

## Browser editor

The hosted editor lives at
`https://toonhuysmans.github.io/pocket-scion-synth/vonck-waves/`.
Performance exposes only the instrument and its four named macros. Designer
retains the complete bass, pad, lead, sequence, articulation, speech, sensor
and shared-effects parameter tree. The Visual Performance uses 32 fixed
instrument profiles whose geometry, palette, camera and density respond to
the same macro and musical state.

The Vonck SysEx identity is `7D 56 57 01`; it intentionally does not accept
the Pocket SCION editor protocol. Saved data uses a new flash magic/version,
so old experimental patch records are not silently interpreted as Vonck
instruments.
