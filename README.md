# BluemchenCsound
**BluemchenCsound** is a custom firmware that enables [Csound](https://csound.com/index.html) to run on the [kxmx_bluemchen](https://kxmx-bluemchen.recursinging.com) Eurorack module.

**kxmx_bluemchen** is an open-source Eurorack module powered by the Electrosmith [Daisy Seed](https://docs.daisy.audio/hardware/Seed3/).

**Csound** is a free and open-source sound and music computing system and programming language. Originally created by Barry Vercoe at MIT in 1985 and actively developed by a global community of musicians, researchers, and engineers.

Csound 7.0, released in 2026, supports the Daisy Seed. However, the Csound repository does not include example code that takes full advantage of the kxmx_bluemchen's hardware features.  

**BluemchenCsound** fills this gap by enabling Csound to access all of the hardware features of kxmx_bluemchen.

![kxmx_bluemchen](./bluemchen.png)

## Features
- **1 rotary encoder with push button functionality**
  - Encoder value(0~1000), toggle & push status, hold time(ms)
- **1 64x32 pixel OLED display**
  - 10x4 characters, with 8 text channels
- **2 potentiometers**
- **1 MicroSD card socket**
  - WAV file read/write support (16bit/24bit PCM, mono/stereo, standard 44 byte header)
  - Tested with 44.1/48/96kHz files/ FAT32-formatted card
- **1 TRS(Type A) MIDI input**
  - Supported MIDI event
    - Note On/Off, Pitch Bend, Control Change, Program Change, Polyphonic Key Pressure, Channel Pressure
  - MIDI output is not supported
  - USB MIDI input is not available
- **2 CV inputs**
  - Bipolar, -5V ~ +5V
- **2 Audio inputs**
- **2 Audio outputs**

## Environment Setup
### macOS
Apple silicon Macs only. Intel Macs are not supported.

[Setup instructions for macOS](./SETUP-INSTRUCTIONS-MAC.md)

You need:
- Xcode Command Line Tools
- Homebrew
- Development tools for Daisy
  - Toolchain
  - Libraries for Daisy (libDaisy and DaisySP)
- Csound library for Daisy
- BluemchenCsound

### Windows & Linux
Since I don't have access to these environments, the setup steps are untested.

## Buid and load BluemchenCsond firmware
[Buid and load instructions](./BUILD-AND-LOAD.md)

## Technical notes
### Sampling rate
libDaisy supports only 5 rates: 8k/16k/32k/48k/96kHz. Unsupported sampling rates (SR in csd) such as 44.1kHz are rounded to the nearest rate.

### Audio Latency & Buffering
An audio buffer is implemented between Daisy Seed and Csound to prevent slow OLED and SD card operations from disrupting audio I/O. However, the buffer may fail to fully compensate for latency, resulting in audio noise.

* **Latency:** About 20 ms round-trip with `sr = 48000` and `ksmps = 48~160`. A larger `ksmps` or a lower `sr` increases it.
* **SD card Note:** Writing to an SD card has a higher overhead than reading from it.
* **OLED Display Note:** The OLED is connected via I2C, which is significantly slower than audio signal processing. To avoid disturbing audio processing, the refresh rate is limited to at most once every 200 ms (5 times per second), and the display is updated only when its content has changed.

### Supported opcode to access WAV file in SD card
Input: diskin2, diskin, loscil, soundin, GEN01
Output: fout

## Feedback
Questions and bug reports are welcome on the [Issues](https://github.com/TetsuyaMiwa/bluemchen-csound/issues) page. This is a personal project, so I cannot guarantee a reply or a fix. Pull requests are not accepted.

## Disclaimer
This project is created using AI-assisted "vibe coding" (while I am a programmer, C++ is not my primary language). As a result, the codebase may contain unusual or redundant logic. However, it has been repeatedly tested on actual hardware. Known limitations are described in [Technical notes](#technical-notes).

This software is provided "as is", without warranty of any kind. See [LICENSE](./LICENSE).
