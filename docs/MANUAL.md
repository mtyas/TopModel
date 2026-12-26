# TopModel User Manual & Physical Modeling Reference Guide

**Version 1.0** | Author: **Matthew Tyas (mtyas)**

---

## Table of Contents

1. [Introduction to TopModel](#1-introduction-to-topmodel)
2. [Interface Overview](#2-interface-overview)
3. [The Header Bar & Preset Management](#3-the-header-bar--preset-management)
4. [Real-Time Physical Visualizer](#4-real-time-physical-visualizer)
5. [The Exciter Engine (Contact Dynamics)](#5-the-exciter-engine-contact-dynamics)
6. [The Resonator Bank (Geometry & Modal Physics)](#6-the-resonator-bank-geometry--modal-physics)
7. [Acoustic Body & Transduction (Pickups)](#7-acoustic-body--transduction-pickups)
8. [Effects Suite (Preamp, Modulation, Reverb)](#8-effects-suite-preamp-modulation-reverb)
9. [Responsive 88-Key Keyboard](#9-responsive-88-key-keyboard)
10. [MIDI Control, Sustain & Mod Wheel Dynamics](#10-midi-control-sustain--mod-wheel-dynamics)
11. [Preset Library Directory](#11-preset-library-directory)

---

## 1. Introduction to TopModel

TopModel is an expressive physical modeling synthesizer. Unlike wavetable, subtractive, or sampled synthesizers, TopModel calculates the mechanical and acoustical physics of physical systems at every audio sample:

$$\text{Excitation Force } F_c(t) \longrightarrow \text{Modal Resonator Bank } \sum_{m=1}^{M} x_m(t) \longrightarrow \text{Acoustic Body and Transducer} \longrightarrow \text{Multi-FX}$$

Because every vibration is simulated dynamically:
- **Velocity transforms timbre, not just amplitude**: Striking harder causes nonlinear felt stiffening, brighter spectral overtones, and amplitude-dependent pitch blooms.
- **Precedent vibration alters strike impact**: Consecutive strikes on a vibrating string take into account the string's momentum and compressed hammer felt ($v_{rel} = v_{hammer} - v_{string}$).
- **Sympathetic Resonance**: Active notes couple into one another through the soundboard bridge, allowing open strings to sing harmonically.

---

## 2. Interface Overview

![Full TopModel UI](images/topmodel_full.png)

The TopModel interface is arranged into clear logical layers:
1. **Header Bar**: Preset browser, saving, undo/redo, voice polyphony, and master output metering.
2. **Upper row**: What strikes (Exciter, left) and what sounds (Resonator, right), with the moving picture of the string, bar or skin.
3. **Lower row**: Body and Pickup (left), then Preamp, Modulation and Reverb (right).
4. **Interactive Keyboard**: Full 88-key responsive layout with pitch bend and mod wheel response.

### Knobs, Values and Pictures

- **Knobs**: Drag up or down. Hold **Shift** for fine steps and **double-click** for the default.
- **Values**: Every knob shows its value underneath. Click the value to type one, with its unit if you like (`250 ms`, `2 s`, `40 %`). Return accepts it and Escape cancels.
- **Right-click** a knob to reset it, to type a value or for MIDI learn.
- **Pictures**: Each section draws what its knobs do to the sound, and you can drag in all of them. While you point at a picture, it names the two knobs it moves and shows their values. Shift moves finely, a double-click goes back to the defaults.
- **Size**: Drag the bottom right corner. Everything grows with the window, and the size is saved with your project.

---

## 3. The Header Bar & Preset Management

![Header Bar](images/header_bar.png)

### Controls

- **Branding Badge**: TOPMODEL | PHYSICAL MODELING SYNTHESIZER | MTYAS.
- **Preset browser**: Click the preset's name to open it. On the left are the categories, with **All presets**, **Favourites**, **Last used** and **Your presets** above them. Type to search in names, categories and descriptions. Click a star to mark a favourite. A click or the up and down keys load a preset while the browser stays open, so you can try one after the other; **Random** loads any of those shown. Return, a double-click, Escape or a click outside close it.
- **Previous / Next Buttons (<, >)**: Step through the presets that the browser shows: the chosen category, or your favourites.
- **SAVE Button**: Saves the sound as a preset of your own, in a category of the list or a new one. It asks before it replaces a preset. Your version of a factory preset hides the original; delete yours and the original comes back.
- **Rename or delete** your own presets with a right-click in the browser. They are files in `%APPDATA%/TopModel/Presets` (Windows) or `~/Library/TopModel/Presets` (Mac).
- **MIDI LEARN Button**: When toggled ON, clicking any rotary knob primes it for MIDI CC mapping. Move any hardware MIDI controller knob to complete assignment.
- **PLAY... Button**: Rolls, strumming, audio input, tuning, MPE and aftertouch (see section 10).
- **UNDO / REDO Buttons**: Step backwards and forwards through parameter adjustments (also Ctrl/Cmd+Z, and Ctrl/Cmd+Y or Ctrl/Cmd+Shift+Z).
- **A B Button**: Keeps two versions of the sound to compare: click to switch, right-click to copy the one you hear to the other. B starts as a copy of A. MIDI assignments stay as they are, Undo starts afresh after a switch, and only the version you hear is saved with the project.
- **VOICES Selector**: Sets polyphony limit (Mono, 2, 4, 8, 12, or 16 voices).
- **MASTER Volume & LED Meters**: Adjusts final plugin output gain with true peak LED indicators (green $\rightarrow$ amber $\rightarrow$ red clipping).

---

## 4. Real-Time Physical Visualizer

![Visualizer](images/visualizer.png)

The picture in the resonator section is a physical oscilloscope driven by the instantaneous vibrational state of the active voices:
- **Standing Wave Motion**: Displays the superposition of active modal partials. Uses continuous phasor envelope tracking ($r_m = \sqrt{x_m^2 + y_m^2}$) so that vibrations remain smoothly animated throughout note attack, sustain, and decay.
- **Boundary Conditions**:
  - *Clamped Tine / Reed*: Clamped on the left, maximum excursion at the free vibrating tip on the right.
  - *Free Bar*: Fixed acoustic nodes at $x_1 \approx 0.224 L$ and $x_2 \approx 0.776 L$ (vibraphone suspension points).
  - *Membrane / Steelpan*: Circular boundary clamping with parabolic antinode deflection.
  - *String*: Fixed bridge mounts at both ends with sinusoidal spatial harmonics.
- **Exciter Indicator (Amber)**:
  - Shows current excitation contact position (contactPos).
  - **Draggable**: Drag it left or right to change where the string is struck, plucked or bowed, and up or down for its hardness (the force of the bow, or the density of the grains). Double-click for the defaults, and Undo brings the old place back.
  - Animates hammer strike impact and spring rebound, bow stick-slip horizontal draw, and particle clusters.
- **Pickup Indicator (Orange)**:
  - Shows current transducer position (pickupPos).
  - **Draggable**: Drag the pickup along the body to sweep through the places where some partials stand still, and up or down for its drive.
  - Displays dynamic magnetic flux rings that breathe with passing vibration displacement.

---

## 5. The Exciter Engine (Contact Dynamics)

![Exciter Panel](images/panel_exciter.png)

The Exciter models the physical contact force $F_c(t)$ delivered into the resonator.

The picture shows the **force on the string** over time for the current settings. Drag it: Click and Hardness for the hammer, Snap and Hardness for the pick, Speed and Force for the bow, Scatter and Density for the grains.

### Exciter Types

1. **Strike (Hammer / Mallet)**:
   - Simulates felt, rubber, or wooden hammer impacts using the Hunt-Crossley model ($F_c = k \cdot \delta^p + c \cdot \delta^p \cdot v_{rel}$).
   - Fast repeated strikes ($< 250\text{ ms}$) compact the hammer felt, dynamically boosting strike hardness and transient click.
2. **Pluck (Plectrum)**:
   - Deflects string until reaching maximum static displacement, then releases with nonlinear plectrum friction.
3. **Continuous Bow**:
   - Stick-slip friction modeling Helmholtz motion. Features Martelé initial hair bite impulse (instant attack) and microscopic rosin friction thermal drift.
4. **Granular Noise**:
   - Generates stochastic micro-impact particle showers across the resonator surface.

### Parameters

- **Hardness**: Controls the elasticity of the contact head (0.0 = soft felt, 1.0 = hard wood/metal). Above 70 % the stroke itself is heard too, stronger the harder it gets: the knock of the stick, the snap of the pick.
- **Position**: Normalized physical contact point along the resonator length ($0.02$ to $0.98$).
- **Snap (Pluck)**: How suddenly the pick lets go.
- **Bow Speed / Bow Force (Bow)**: How fast the bow is drawn and how hard it presses. **Bite** sets how hard it grips at the start.
- **Mallet Click / Pick Noise**: High-frequency acoustic transient level generated on initial impact.
- **Rosin Bite (Bow)**: Microscopic friction roughness of the bow hair.
- **Density / Scatter (Noise)**: Frequency and spatial spread of granular impacts.

---

## 6. The Resonator Bank (Geometry & Modal Physics)

![Resonator Panel](images/panel_resonator.png)

The Resonator Bank consists of up to 32 coupled second-order modal oscillators:

$$\ddot{x}_m + 2\gamma_m \dot{x}_m + \omega_m^2 x_m = \frac{1}{m_{eff}} (F_c \cdot \sin(m \pi \xi) + F_{symp})$$

### Resonator Geometries

1. **String**: Harmonic overtone series $f_m = m \cdot f_0 \sqrt{1 + B m^2}$.
2. **Clamped Tine**: Cantilever bar (Rhodes) with inharmonic ratios $f_m = f_0 \cdot [1, 6.27, 17.55, 34.39, \dots]$ and bell chime.
3. **Free Bar**: Supported bar (Marimba, Xylophone) with undercut tuning arch ratios $f_m = f_0 \cdot [1, 3.98, 9.25, \dots]$.
4. **Circular Membrane**: Drum head with Bessel function zeros $f_m = f_0 \cdot [1, 1.59, 2.14, 2.30, 2.65, \dots]$.
5. **Metallic Plate**: 2D Chladni plate resonance with dense high-frequency dispersion.
6. **Clamped Reed**: Electrostatic reed (Wurlitzer) with prominent odd harmonics ($1, 3, 5, 7$).
7. **Steelpan Shell**: Tuned concave steelpan surface with octave and fifth overtone coupling.

### Pictures

- **Partials of a C4**: Which overtones ring, and how strongly. Drag for the brightness and, depending on the resonator, the inharmonicity, the material or the muffling.
- **How long it rings**: Drag for the decay and the damper.
- **Pitch after the stroke** (membrane): Drag for how far the pitch falls and how long that takes.

### Parameters

The knobs follow the resonator, and some names change with it. The membrane, for example, has Tension / Tone and Muffle, and the tine has Tine Bell and Tonebar Sustain.

- **Decay**: Master acoustic decay duration ($0.02\text{ s}$ to $8.0\text{ s}$).
- **Pitch Bend** (membrane): How far the pitch falls after a hard stroke, in semitones.
- **Bend Time** (membrane): How long that fall takes.
- **Brightness**: How strong the high partials are (frequency-dependent damping $\gamma_m$).
- **Inharmonic** (string, plate): Pushes the partials away from a harmonic series, towards piano wire and then bells (the stiffness factor $B$).
- **Damper**: What is left ringing when you let go of the key.
- **Beat / Bloom**: Amplitude of detuned orthogonal twin modes ($y_1, y_2$) creating natural acoustic chorusing and phase beating.
- **Material**: Balances metallic vs. wooden modal damping profiles.

### Morphing

The second list picks another shape, and the **MORPH** knob turns the resonator into it. Every partial slides to its new pitch, decay time and strength, so half way between a string and a plate is an object that doesn't exist. Notes that are already sounding move along, and the knob can be automated. At 0 % the sound is exactly the first shape's.

### Prepared Strings

The third list fixes something to the string (or bar, or skin). **SIZE** and **PLACE** appear once an object is chosen, and the visualizer shows it riding on the string. Drag it there: sideways for the place, up or down for the size.

| Object | What it does |
| :--- | :--- |
| **Rubber** | Mutes the partials that move at that place; a large piece leaves a thud |
| **Bolt** | Lies loose on the string. Its weight lowers those partials, and every strong swing throws it up: it rattles, never twice the same, until the string is too quiet to lift it |
| **Screw** | Wedged between the strings, it raises them and shortens the note, and its thread grinds against the wire: a sizzle that comes and goes at random |
| **Paper** | Buzzes against the string for as long as it swings widely |

A partial that stands still at the object's place doesn't notice it. At 50 % that is every even one, at 33 % every third.

---

## 7. Acoustic Body & Transduction (Pickups)

![Body & Pickup Panel](images/panel_body_pickup.png)

The two curves show what the body adds and what the pickup hears. Drag the first for Size and Resonance, the second for Tone and Drive.

### Acoustic Body Coupling

Couples the modal resonators to a resonant physical cavity or soundboard:
- **Body Types**: Off, Acoustic Guitar, Piano Soundboard, Violin Body, Rhodes Tonebar, Drum Shell, Wurli Reed Bar, Harp Soundbox, Marimba Resonator, Steel Drum Barrel.
- **Body Size**: Scales the formant resonant frequencies ($0.5\times$ to $2.5\times$).
- **Body Resonance**: Q-factor / sharpness of body cavity modes.
- **Body Mix**: Wet/dry balance of acoustic body resonance.
- **LOAD...**: Uses a recording as the body instead: tap a guitar, a cabinet or a bucket, record it, and load the file (WAV, AIFF, FLAC or OGG; the first 2 seconds from the hit are used), or drop the file on the panel. Impulse responses work too. **Size** then makes the body larger and lower or smaller and higher, **Resonance** sets how long it rings (all the way up: as recorded), and **Body Mix** how much of it you hear. The recording is saved inside your project and presets, so the file isn't needed afterwards. **REMOVE** goes back to the modelled body, and so does choosing a preset without a recording.

### Pickup Transduction

Converts mechanical vibration into an electrical audio signal:
- **Pickup Types**:
  - Electromagnetic: Magnetic coil measuring string velocity $\dot{x}$.
  - Piezo: Contact transducer measuring pressure/displacement $x$.
  - Microphone: Measures pressure in acoustic air space.
  - Electrostatic: Measures variable capacitance gap (Wurlitzer reed bark).
  - Clavinet Dual-Coil: Hum-canceling dual magnetic coils with sharp inductive resonance.
- **Position**: Normalized physical location of the pickup sensor.
- **Bark / Drive**: Pushes nonlinear magnetic or electrostatic saturation when vibrating close to the pole piece.
- **Tone**: Post-transduction brightness and low-pass contour.

---

## 8. Effects Suite (Preamp, Modulation, Reverb)

![FX Panel](images/panel_fx.png)

Each effect has its picture: what the preamp does to a wave, the movement of the modulation (or the echoes of the tape delay), and the tail of the reverb. Drag them for Tone and Drive, Rate and Depth, Size and Damp.

### Preamp

- **Modes**, from gentle to rough. All of them are free of digital aliasing at normal playing levels:
  - Clean: Changes nothing.
  - Transformer: An iron core. The bass saturates first and grows thick, the top stays open.
  - Console: A solid-state channel, clean for long, then a firm edge.
  - Warm Tube: A triode, with the even harmonics of the lopsided curve.
  - Germanium: One transistor off its middle: a lopsided fuzz that thins out as the note fades.
  - Diodes: Two diodes back to back. Hard, buzzy, square.
  - Analog Tape: Soft saturation with a gentle loss of treble.
- **Drive**: Saturation amount.
- **Tone**: Preamp tilt equalization.
- **Level**: Output trim gain.

### Modulation Multi-FX

- **Modes**:
  - Chorus, Flanger, Ensemble (three phases, as in string machines), Tremolo (left against right) and Phaser (six stages; it stays stable up to 100 % depth).
  - Wow & Flutter: A tape machine that has seen better days. **Wow** and **Wow Rate** set the slow drift, **Flutter** and **Flutter Rate** the quick trembling (up to 60 Hz, where it turns into a growl). **Mix** at 100 % is tape alone; below that the detuned copy beats against the original.
  - Tape Delay: Echoes left and right that lose treble with every repeat. The second list ties the time to the **tempo of the song**, from 1/32 to a whole bar, with triplets and dotted notes; the right side plays three quarters of it. Change the time and the tape changes speed, as a real one does. **Wobble** makes the tape run unsteadily.
- **Shape** (second list): the path of the movement. Sine, Triangle, Ramp, Pulse, **Wander** (glides from one random place to the next) and **Steps** (jumps between them).
- **Random**: Makes every turn a little faster or slower, wider or narrower than the last. At 0 % the movement repeats exactly.
- **Rate, Depth, Mix**: How fast, how far and how much.

### Reverb Acoustics

- **Types**:
  - Plate: 1960s steel plate reverb with high-density diffusion and sparkling metallic tail.
  - Room: Intimate acoustic studio chamber with natural early reflections.
  - Hall: Expansive concert hall with cathedral pre-delay and smooth long decay.
  - Spring: Three springs in a tank. High notes travel slower along a coil than low ones, so every echo is drawn out into a chirp, and again on each trip. Play short, hard notes to hear it drip. **Size** is how long the springs keep going, **Damp** the felt at their ends.
- **Size**: Virtual room dimensions.
- **Damp**: High-frequency absorption.
- **Rev Mix**: Reverb wet/dry blend.

---

## 9. Responsive 88-Key Keyboard

![Keyboard](images/keyboard.png)

- Spans standard 88-note acoustic piano range: **A0 (MIDI 21) to C8 (MIDI 108)**.
- 52 white keys dynamically scale to fill 100% of the window width with zero side margins.
- Mouse-click playable with velocity mapped to vertical click position.
- Highlights active notes received via external MIDI in real time.

---

## 10. MIDI Control, Sustain & Mod Wheel Dynamics

- **One string per key**: Playing a key that still rings strikes the same string again, with whatever movement it has left. It doesn't start a second one.
- **Letting go**: How fast you release a key sets how hard the damper lands, on keyboards that send release velocity.
- **MIDI CC 64 (Sustain Pedal)**:
  - Continuous pedals work: from about a fifth of the way down the dampers start to lift, and from halfway they are clear. In between, notes die away more slowly.
  - Pressing the pedal while a released note still rings catches it.
  - Holding the sustain pedal down lifts dampers across all 88 strings, boosting **Sympathetic Bridge Coupling by $3.2\times$** for a singing soundboard resonance.
- **MIDI CC 66 (Sostenuto)**: Holds only the keys that are down when you press it.
- **MIDI CC 67 (Soft Pedal)**: Softer felt and a lighter strike for the notes that follow.
- **MIDI CC 1 (Mod Wheel)**:
  - Dynamically injects organic acoustic vibrato and micro-drift across all active modal resonators.
- **Pitch Bend**:
  - The range is set in **PLAY...** (2 semitones unless you change it).
  - Smoothly bends fundamental frequency in real time **during note sustain and decay** without clicks or mode resets.
- **MIDI Learn**:
  - Click MIDI LEARN in the header bar.
  - Click any rotary knob on the interface. (Or right-click a knob and choose MIDI learn.)
  - Move a physical fader or knob on your hardware controller to bind CC instantly.
  - CC badges (e.g. CC74) appear automatically in the corner of mapped knobs.
  - Mappings are saved in your project, and are also what new instances start with. Opening a project doesn't change what new instances start with.

### The PLAY... Window

- **Roll**: Strikes a held key again and again, up to 24 times a second, for marimba rolls and mandolin tremolo. Strokes alternate a little in strength and timing. It has no effect on the bow.
- **Strum**: Spreads the notes of a chord by up to 150 ms each, in the order they arrive.
- **Audio Input**: Sound sent to the plugin's sidechain shakes the strings of the keys you hold, together with the exciter or instead of it. Strings answer most to sound at their own pitch. Your DAW needs to route a track to TopModel's sidechain first.
- **Aftertouch**: How much aftertouch presses the bow, or adds vibrato to other exciters.
- **Bend Range**: Pitch wheel range in semitones.
- **MPE**: For MPE keyboards. Each key has its own pitch bend (set **MPE Bend** to match your keyboard, usually 48) and pressure, and the slide position moves the strike point.
- **Tuning**: Built-in scales, Scala files (.scl and .kbm) and MTS-ESP. The tuning is saved in your project.

Roll, strum and the audio input are part of a preset. The keyboard settings and the tuning are not, so changing presets leaves them alone.

---

## 11. Preset Library Directory

TopModel includes **57 new presets**, each with a line about it in the browser, and all of the 208 presets of version 1:

| Category | Presets | What is in it |
| :--- | :---: | :--- |
| **Keys** | 9 | Tine and reed pianos, a felt upright, pianos with bolts and screws, a clavinet through the phaser, a celesta, a worn toy piano |
| **Bass** | 7 | Upright, transformer and germanium basses, slap, a tine sub, a bowed wreck, a rubber mute |
| **Plucks** | 9 | Steel and nylon guitars, surf guitar with springs, harp, kalimba, harpsichord, sitar, echoes in tempo |
| **Bowed** | 6 | Cello, fiddle, a string machine, bowed vibraphone and glass, a fuzz lead |
| **Pads** | 6 | Slow bronze, air over strings, old tape, a frozen phaser, half bell half string |
| **Mallets** | 7 | Marimbas (one rolls by itself), vibraphone, steel pan, gamelan, a failing music box |
| **Drums** | 7 | Toms, a kick, hand drum, timpani roll, brushes, scrap metal, a dub rim shot |
| **Textures** | 6 | Kicked spring tank, rain on tin, a cassette left in the sun, clockwork, a chopped drone |
| **V1 Bass, V1 Lead, V1 Keys, V1 Plucks, V1 Pads, V1 Percussion** | 208 | The presets of version 1 |

---

*TopModel is open-source software licensed under the GNU General Public License v3.0 (GPL-3.0).*
