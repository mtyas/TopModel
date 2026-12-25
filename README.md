# TopModel

**Physical Modeling Synthesizer** | Created by **mtyas**

[![Presets](https://img.shields.io/badge/Presets-208_Handcrafted_Factory-purple.svg?style=for-the-badge)](docs/MANUAL.md#11-preset-library-directory)
[![Latest Release](https://img.shields.io/github/v/release/mtyas/TopModel?color=brightgreen&label=Download%20Release&style=for-the-badge)](https://github.com/mtyas/TopModel/releases/latest)
[![Formats](https://img.shields.io/badge/Formats-VST3_%7C_CLAP_%7C_Standalone-green.svg?style=for-the-badge)](https://github.com/free-audio/clap)
[![License](https://img.shields.io/badge/License-GPL_3.0-lightgrey.svg?style=for-the-badge)](LICENSE)

---

> ### 🎵 Immediate Musical Playability: 208 Handcrafted Factory Presets
> **You do not need a degree in acoustic physics to create expressive, organic instruments.**
> TopModel ships with **208 production-ready, handcrafted factory presets** spanning 6 inspiring categories:
> - 🎹 **Keys (41)**: Living electro-acoustic pianos, Rhodes-style cantilever tines, and vintage Wurlitzer reeds with mechanical knock.
> - 🎸 **Plucks & Strings (33)**: Harps, kotos, nylon/steel guitars, and acoustic soundboard blooms with plectrum angle control.
> - 🎻 **Leads (32)**: Singing bowed plates, soaring tube leads and crystalline tine soloists.
> - 🥁 **Percussion & Mallets (37)**: Tuned marimba bars, vibraphones, steelpans, and dynamic acoustic drum skins.
> - 🔊 **Bass (32)**: Deep upright basses, thumb plucks, and aggressive resonant acoustic subs.
> - 🌌 **Pads & Textures (33)**: Sympathetic soundboard washes, ethereal crystalline plates, and harmonic drones.
> 
> *Load a patch, touch your keyboard, and play. The physics happen automatically under your fingers.*

---

<p align="center">
  <img src="docs/images/topmodel_full.png" alt="TopModel Physical Modeling Synthesizer" width="100%">
</p>

> ### ⚡ Quick Action & Links
> - [📥 **Download Pre-Built Binaries (Windows / macOS / Linux)**](https://github.com/mtyas/TopModel/releases/latest)
> - [📖 **Read Full User Manual (`docs/MANUAL.md`)**](docs/MANUAL.md)
> - [🎛️ **Studio Ecosystem Routing (Pairs Well With)**](#️-pairs-well-with-studio-ecosystem-synergy)

---

## 🎻 Sonic Character & Overview

TopModel generates **100% of its sound in real time** through continuous mathematical simulation of physical vibrating bodies: strings, tines, bars, membranes, plates, reeds, and acoustic soundboards.

Unlike conventional sample playback libraries that play the same pre-recorded `.wav` file at different volumes, TopModel's virtual materials possess physical inertia, memory, and elasticity. Strike a virtual string slightly harder, and the hammer felt compresses, altering contact duration and unleashing bright non-linear overtones. Play a fast repeated passage, and the virtual hammer strikes a body that is already vibrating, producing natural acoustic flams, woody body knocks, and phase shifts that make your virtual performances breathe with lifelike realism.

---

## 🌟 Innovation Spotlight: Breakthrough Physical DSP

> [!IMPORTANT]
> ### 🔨 Hunt-Crossley Non-Linear Contact Collision Mechanics
> Older physical modeling synthesizers relied on primitive Karplus-Strong delay lines with static impulse excitation. TopModel computes **true non-linear contact mechanics using the Hunt-Crossley collision equation**:
> $$F(t) = k \cdot x(t)^\alpha + c \cdot x(t)^\alpha \cdot \dot{x}(t)$$
> It calculates the instantaneous physical interaction between virtual hammer felt compression and string restoring force. The harder you strike the keyboard, the more the felt compresses, causing the hammer to rebound faster and inject authentic acoustic "bite" that sample libraries cannot replicate.

> [!TIP]
> ### 🎻 Chaotic Rosin Thermal Drift
> When bowing an acoustic instrument, bow hair is coated in sticky rosin. As a musician bows harder and faster, physical friction generates heat, microscopically melting the rosin layers and dynamically modulating its stick-slip grip against the string. TopModel simulates this **thermal drift equation in real time**, injecting organic grit, microscopic harmonic jitter, and authentic rosin grip into every bowed note.

> [!NOTE]
> ### 🌉 Multi-Note Sympathetic Bridge Coupling
> When notes are played together, vibration transfers through the virtual bridge into the soundboard, acoustically exciting the other strings. Holding down the **Sustain Pedal (CC 64)** lifts dampers across all virtual strings, causing active notes to bloom into a lush, resonant acoustic halo.

> [!TIP]
> ### 🔩 Shapes That Don't Exist, and Prepared Strings
> **Morph** slides every partial of one resonator into another, so a string can turn to bronze while it rings. **Prepared** strings carry a piece of rubber, a bolt, a screw or a strip of paper at the place you choose.

---

## 🎛️ Pairs Well With: Studio Ecosystem Synergy

TopModel is part of the **MTYAS Audio Suite** and thrives when connected to generative sequence drivers:

```
               +--------------------------------------+
               |          MidiFlux (Sequencer)        |
               | - Algorithmic scale progressions     |
               | - Humanized micro-timing offsets     |
               | - Dynamic velocity curves            |
               +-------------------+------------------+
                                   | MIDI Note & Dynamic Micro-Timing
                                   v
               +--------------------------------------+
               |          TopModel (Physical Synth)   |
               | - Hunt-Crossley hammer collisions    |
               | - Rosin thermal stick-slip friction  |
               | - Sympathetic soundboard bloom       |
               +-------------------+------------------+
                                   | Organic Acoustic Audio
                                   v
               +--------------------------------------+
               |          OmniSplit (Audio FX)        |
               | - Deconstruct mallet click vs decay  |
               | - Spatial Mid/Side stereo widening   |
               +--------------------------------------+
```

### 1. 🎹 MidiFlux $\to$ TopModel (The Algorithmic Brain Feeding the Physical Body)
- **Why It Pairs**: Physical modeling synthesizers respond to velocity and timing variations **exponentially better than sample players**. Static MIDI notes result in static acoustic excitation. But when notes hit a virtual string with micro-timing variations and nuanced velocities, the mathematical collision friction changes on every single strike.
- **Workflow**: Route **MidiFlux** into TopModel. Use MidiFlux's **Humanizer** block (with subtle time jitter $\pm 8\text{ms}$ and velocity drift) and the **Scale Progression Sequencer** to feed dynamic note streams into TopModel's *Hammer Strike* or *Pluck* exciter. Every note strikes the physical model at a slightly different speed and phase state, creating an astoundingly organic, lifelike performance that neither plugin could achieve alone.

### 2. ✂️ TopModel $\to$ OmniSplit (Acoustic Transient & Body Separation)
- **Why It Pairs**: Physical modeling produces extreme initial impact transients (hammer thud, plectrum click, or tracker knock) followed by lush, acoustic soundboard decay.
- **Workflow**: Route TopModel into **OmniSplit**. Use OmniSplit's **Transient Splitter** to isolate the initial strike transient from the sustained soundboard bloom. Warm the sustain body with a vintage tube saturator while keeping the initial strike crisp, punchy, and articulate in the stereo mix.

---

## 📸 Interface & Panel Architecture

Every section draws what it does to the sound, and **every one of those pictures can be edited by dragging it**: the force on the string, the partials, the decay, the body, the pickup, the preamp, the modulation and the reverb tail. At the top, drag the hammer, the pickup or the object on the string to where you want it. Click a value to type it, hold Shift for fine steps, double-click for the default. The window can be resized and everything grows with it.

| Exciter & Resonator Modeling | Acoustic Body & Transducer Pickups |
| :---: | :---: |
| ![Exciter & Resonator](docs/images/exciter_resonator.png) | ![Body & Transducers](docs/images/body_pickup_fx.png) |
| *4 exciters (hammer, pick, bow, grains) and 7 resonators. The pictures show the force on the string, the partials, and how long they ring.* | *9 acoustic bodies or your own recording, and 5 pickups. The curves show what the body adds and what the pickup hears.* |

| Real-Time Physical Modal Visualizer | Studio Multi-FX Suite |
| :---: | :---: |
| ![Visualizer](docs/images/visualizer.png) | ![Multi-FX](docs/images/panel_fx.png) |
| *Continuous modal phasor envelope tracking ($r_m = \sqrt{x_m^2 + y_m^2}$) displaying live standing wave oscillations.* | *Analog Tube ADAA preamp, 7 modulation modes (Chorus, BBD Ensemble, Flanger), and 4 algorithmic reverbs.* |

---

## 📦 Downloads & Installation

Pre-compiled production binary releases are available from the [**Releases Page**](https://github.com/mtyas/TopModel/releases/latest):

| Format | Windows Destination | macOS Destination | Linux Destination |
| :--- | :--- | :--- | :--- |
| **VST3** | `%LOCALAPPDATA%\Programs\Common\VST3\TopModel.vst3` | `~/Library/Audio/Plug-Ins/VST3/TopModel.vst3` | `~/.vst3/TopModel.vst3` |
| **CLAP** | `%LOCALAPPDATA%\Programs\Common\CLAP\TopModel.clap` | `~/Library/Audio/Plug-Ins/CLAP/TopModel.clap` | `~/.clap/TopModel.clap` |
| **Standalone** | Any directory (`TopModel.exe`) | `/Applications/TopModel.app` | `/usr/local/bin/TopModel` |

---

## ⚙️ Architecture & Engineering Specifications

- **C++20 & JUCE 8 Framework**: Fully vector-optimized DSP pipeline.
- **Zero-Allocation Audio Thread**: Real-time memory safety ensures zero audio dropouts or buffer underruns at 32-sample buffer sizes.
- **Played like the real thing**: One string per key that you can strike again while it rings, half-pedalling, sostenuto and soft pedals, release velocity, rolls and strumming.
- **MPE and Microtuning**: Bend, pressure and strike position for every key, Scala files and MTS-ESP.
- **Audio Input**: Send any sound to the sidechain and let it shake the strings you hold.
- **Full MIDI Learn**: Right-click any physical modeling parameter to bind directly to hardware MIDI controllers.

### Building from Source

```bash
git clone https://github.com/mtyas/TopModel.git
cd TopModel
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TopModel_All
```

---

## 📄 License & Credits

Copyright © 2026 **mtyas**. Released under the **GPL 3.0 License**.  
Crafted with [JUCE](https://juce.com) and [CLAP Extensions](https://github.com/free-audio/clap).
