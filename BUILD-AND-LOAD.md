# Buid and load BluemchenCsond firmware
## Initial configuration of Daisy Seed
Load custom bootloader (from the Csound distribution) to Daisy Seed
> [!NOTE]
> These steps only need to be performed once per Daisy Seed. You do not need to run this every time you replace the BluemchenCsound firmware.

1. Connect your Daisy Seed to your PC via USB.
2. Put the Daisy Seed into bootloader mode:
   1. Hold down the BOOT button.
   2. Press and release the RESET button.
   3. Release the BOOT button.
3. Run the following commands in a terminal to flash the bootloader program:
   ```bash
   cd ~/projects/DaisyExamples/DaisyCsoundExamples/BluemchenCsound
   make program-boot
   ```
4. Check that the log shows `File downloaded successfully`.
   - The following error message can be safely ignored:
     ```text
     dfu-util: Error during download get_status
     make: *** [program-boot] Error 74
     ```

## Build your BluemchenCsound firmware
1. Create `bluemchen_csound.h` with your Csound csd file. The csd text is embedded in the firmware as a C++ raw string literal:
   ```cpp
   #ifndef BLUEMCHEN_CSOUND_H
   #define BLUEMCHEN_CSOUND_H

   #include <string>

   std::string csd_text = R"csd(
   <CsoundSynthesizer>
   ...your csd goes here...
   </CsoundSynthesizer>
   )csd";
   #endif
   ```
   - Replace everything from `<CsoundSynthesizer>` to `</CsoundSynthesizer>` with your own csd. Keep the rest of the file as it is.
   - You don't have to specify CsOptions (-odac and -idac are not neccessary). "-n -M0 -dm0" is configured inside the firmware.
2. Navigate to the BluemchenCsound directory and run `make` in a terminal.
   ```bash
   cd ~/projects/DaisyExamples/DaisyCsoundExamples/BluemchenCsound
   make
   ```
   - To rebuild from scratch, run `make clean` (it removes the `build` directory) before running `make` again.

## Load BluemchenCsound firmware to Daisy Seed
1. Connect your Daisy Seed to your PC via USB.
2. Press and release the RESET button.
3. While an LED under BOOST button is slowly fading in and out, press and release the BOOT button.
   - The LED under BOOST button will blink rapidly for a moment, then quickly return to fading in and out.
4. Run the following commands in a terminal to upload the firmware:
   ```bash
   make program-dfu
   ```
5. Check that the log shows `File downloaded successfully`.
   - The following error message can be safely ignored:
     ```text
     dfu-util: Error during download get_status
     make: *** [program-dfu] Error 74
     ```
6. Once the firmware is loaded, it starts running Csound on the Daisy Seed.
   - `Audio started` will appear on OLED if no issues occur (when OLED display is not configured in csd).
7. The `build` directory can be saved elsewhere for future reuse. To switch firmware, simply replace the build directory and re-run the [Load BluemchenCsound firmware to Daisy Seed](#load-bluemchencsound-firmware-to-daisy-seed) steps.

> [!NOTE]
> If a microSD card is not inserted into the slot at startup, `"SD init no card"` will appear on the display for 5 seconds, after which initialization continues normally. **Hot-swapping is not supported**. If you wish to insert an SD card later, please power off the Daisy Seed first.