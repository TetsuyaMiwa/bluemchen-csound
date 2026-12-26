# Setup Instructions for macOS<!-- omit in toc -->
> [!IMPORTANT]
> These instructions are for Macs with Apple silicon (ARM64). Intel Macs are not supported.

## Table of Contents<!-- omit in toc -->
- [Xcode Command Line Tools](#xcode-command-line-tools)
- [Homebrew](#homebrew)
- [Development tools for Daisy](#development-tools-for-daisy)
  - [Toolchain](#toolchain)
  - [Libraries for Daisy](#libraries-for-daisy)
- [Csound library for Daisy](#csound-library-for-daisy)
- [BluemchenCsound](#bluemchencsound)
- [Tested environment](#tested-environment)

## Xcode Command Line Tools
Xcode Command Line Tools is necessary to use commands such as git and make.  
For installation instructions, visit Apple Developer Documentation:  
https://developer.apple.com/documentation/xcode/installing-the-command-line-tools  

You can skip installing the Xcode Command Line Tools if you already have Xcode installed.

## Homebrew
For installation instructions, visit Homebrew official page:  
https://brew.sh/

## Development tools for Daisy
### Toolchain
Electrosmith provides the [instruction](https://docs.daisy.audio/tutorials/cpp-dev-env/). However, it is not very helpful as of 2026 because the toolchain for Mac (DaisyToolchain-macos-installer-x64-0.2.0) is for Intel(x86_64) Mac. You can use it with Rosetta 2, but [macOS 28 or later will not support it](https://developer.apple.com/news/?id=w5ngl9k2).

Instead, installing the latest toolchain for ARM64 (Apple Silicon) is recommended. Homebrew is necessary for this task.

1. Run `brew install dfu-util open-ocd`
2. Run `brew install --cask gcc-arm-embedded`
  - This installs the latest toolchain for ARM64 (Apple Silicon) Mac. Note it does not support Intel Mac

### Libraries for Daisy
Clone `DaisyExamples` repository and build libraries (libDaisy and DaisySP)  
(Assuming you clone it in ~/projects/DaisyExamples)  
For more details, please refer to https://github.com/daisyaudio/DaisyExamples

1. Create `projects` directory under your home directory (`~/`).
2. Clone `DaisyExamples` repository
   ```bash
   cd ~/projects
   git clone --recursive https://github.com/daisyaudio/DaisyExamples
   ```
3. Before compiling the source, edit DaisyExamples/DaisySP/Makefile to suppress build errors in DaisySP:
   ```text
   Original:
   CFLAGS = $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) -Wall -Werror -fdata-sections -ffunction-sections
   
   Edited:
   CFLAGS = $(MCU) $(C_DEFS) $(C_INCLUDES) $(OPT) -Wall -fdata-sections -ffunction-sections
   ```
4. Build the libraries:
     ```bash
     cd ~/projects/DaisyExamples
     ./ci/build_libs.sh
     ```
   - You can build everything in the repository at once, but building only the two libraries is sufficient to use BluemchenCsound.

## Csound library for Daisy
1. Go to the [Csound download page](https://csound.com/download.html)
2. Download the library from `Embedded & Microcontrollers` > `ARM Cortex-M7`
3. Unzip the file and relocate `include`,`lib` and `DaisyCsoundExamples` folders:
   ```text
   DaisyExamples
   ├── ci/
   ├── cube/
   ├── DaisyCsoundExamples/  <--
   ├── DaisySP/
   ├── dist/
   ├── field/
   ├── include/  <--
   ├── legio/
   ├── lib/      <--
   ├── libDaisy/
   ├── ...
   ```

## BluemchenCsound
1. Clone BluemchenCsound and copy its `BluemchenCsound` directory into DaisyCsoundExamples directory:
   ```bash
   cd ~/projects
   git clone https://github.com/TetsuyaMiwa/bluemchen-csound.git
   cp -R bluemchen-csound/BluemchenCsound DaisyExamples/DaisyCsoundExamples/
   ```
   - Alternatively, click the green `<> Code` button at the top of the page and select Download ZIP.
2. Copy `midiBuffer.h` in DaisyCsoundExamples/DaisyPodSynth to `BluemchenCsound` directory
   - `midiBuffer.h` is part of the Csound distribution, so it is not redistributed in the BluemchenCsound repository.
3. The directory should look like this:
   ```text
   DaisyExamples
   ├── ci/
   ├── cube/
   ├── DaisyCsoundExamples/
   │   ├── BluemchenCsound/             <--
   │   │   ├── bluemchen_csound.cpp     <--
   │   │   ├── bluemchen_csound.h       <--
   │   │   ├── daisy_bluemchen.cpp      <--
   │   │   ├── daisy_bluemchen.h        <--
   │   │   ├── Makefile                 <--
   │   │   └── midiBuffer.h             <--
   │   ├── DaisyCsoundGenerative/
   │   └── ...
   ├── DaisySP/
   └── ...
   ```

## Tested environment
Confirmed on a clean install of macOS 27.3.1 (Apple Silicon).

- Xcode Command Line Tools: 27.3.0.0.1796019205
- dfu-util: 0.11
- open-ocd: 0.12.0
- gcc-arm-embedded: 16.2.rel1
- libDaisy: @0808720
- DaisySP: @599511b
- Csound library: 7.0.0
