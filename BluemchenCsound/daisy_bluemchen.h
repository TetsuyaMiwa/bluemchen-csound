/*
 * Based on libDaisy by Electrosmith and kxmx_bluemchen by recursinging.
 * 
 * Copyright (c) 2019 Electrosmith
 * Copyright (c) 2020 recursinging
 * Copyright (c) 2026 Tetsuya Miwa
 *
 * Modified by Tetsuya Miwa, 2026.
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once
#ifndef DSY_BLUEMCHEN_BSP_H
#define DSY_BLUEMCHEN_BSP_H

#include "daisy_seed.h"
#include "dev/oled_ssd130x.h"

namespace daisy
{
/**
    @brief Class that handles initializing all of the hardware specific to the Daisy Patch Board. \n 
    Helper funtions are also in place to provide easy access to built-in controls and peripherals.
    @author Stephen Hensley
    @date November 2019
    @ingroup boards
*/
class DaisyBluemchen
{
  public:
    /** Controls(Knobs&CV) */
    enum Ctrl
    {
        CTRL_1,    /** &  */
        CTRL_2,    /** & */
        CTRL_3,    /** & */
        CTRL_4,    /** & */
        CTRL_LAST, /** & */
    };

    DaisyBluemchen() {}
    ~DaisyBluemchen() {}

    /** Init related stuff. */
    void Init(bool boost = false);

    /** Starts the callback
    \param cb Interleaved callback function
    */
    void StartAudio(AudioHandle::InterleavingAudioCallback cb);

    /** Updates the Audio Sample Rate, and reinitializes.
     ** Audio must be stopped for this to work.
     */
    void SetAudioSampleRate(SaiHandle::Config::SampleRate samplerate);

    /** Sets the number of samples processed per channel by the audio callback.
     */
    void SetAudioBlockSize(size_t blocksize);

    /** Returns the rate in Hz that the Audio callback is called */
    float AudioCallbackRate();

    /**
       Start analog to digital conversion.
     */
    void StartAdc();

    /** Process digital controls */
    void ProcessDigitalControls();

    /** Public Members */
    DaisySeed     seed;        /**<# */
    Encoder       encoder;     /**< & */
    AnalogControl knob1,       /**< & */
        knob2,                 /**< & */
        cv1,                 /**< & */
        cv2,                 /**< & */
        *controls[CTRL_LAST];     /**< & */
    MidiUartHandler midi;
    OledDisplay<SSD130xI2c64x32Driver>
        display; /**< OLED Display */

  private:
    void SetHidUpdateRates();
    void InitEncoder();
    void InitControls();
    void InitMidi();
    void InitDisplay();
};

} // namespace daisy
#endif
