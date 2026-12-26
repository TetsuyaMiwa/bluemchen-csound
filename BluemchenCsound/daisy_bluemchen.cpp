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

#include "daisy_bluemchen.h"

using namespace daisy;

// # Rev3 and Rev4 with newest pinout.
// Compatible with Seed Rev3 and Rev4
constexpr Pin ENC_A_PIN     = seed::D27;
constexpr Pin ENC_B_PIN     = seed::D26;
constexpr Pin ENC_CLICK_PIN = seed::D28;

constexpr Pin KNOB_1_PIN = seed::D16; //A1, pot1
constexpr Pin KNOB_2_PIN = seed::D15; //A0, pot2
constexpr Pin CV_1_PIN   = seed::D21; //A6, cv1
constexpr Pin CV_2_PIN   = seed::D18; //A3, cv2

/*
// Leaving in place until older hardware is totally deprecated.
#ifndef SEED_REV2

// Rev2 Pinout
// Compatible with Seed rev1 and rev2

#define SW_1_PIN 28
#define SW_2_PIN 29

#define ENC_A_PIN 27
#define ENC_B_PIN 26
#define ENC_CLICK_PIN 14

#define LED_1_R_PIN 21
#define LED_1_G_PIN 20
#define LED_1_B_PIN 19
#define LED_2_R_PIN 0
#define LED_2_G_PIN 25
#define LED_2_B_PIN 24

#else

// Rev1 Pinout
// Compatible with Seed rev1 and rev2

#define SW_1_PIN 29
#define SW_2_PIN 28

#define ENC_A_PIN 27
#define ENC_B_PIN 26
#define ENC_CLICK_PIN 1

#define LED_1_R_PIN 21
#define LED_1_G_PIN 20
#define LED_1_B_PIN 19
#define LED_2_R_PIN 0
#define LED_2_G_PIN 25
#define LED_2_B_PIN 24

#endif
*/

void DaisyBluemchen::Init(bool boost)
{
    // Set Some numbers up for accessors.
    // Initialize the hardware.
    seed.Configure();
    seed.Init(boost);
    InitEncoder();
    InitControls();
    InitMidi();
    InitDisplay();
    SetAudioBlockSize(48);
}

void DaisyBluemchen::SetHidUpdateRates()
{
    for(int i = 0; i < CTRL_LAST; i++)
    {
        controls[i]->SetSampleRate(AudioCallbackRate());
    }
}

void DaisyBluemchen::StartAudio(AudioHandle::InterleavingAudioCallback cb)
{
    seed.StartAudio(cb);
}

void DaisyBluemchen::SetAudioBlockSize(size_t size)
{
    seed.SetAudioBlockSize(size);
    SetHidUpdateRates();
}

void DaisyBluemchen::SetAudioSampleRate(SaiHandle::Config::SampleRate samplerate)
{
    seed.SetAudioSampleRate(samplerate);
    SetHidUpdateRates();
}

float DaisyBluemchen::AudioCallbackRate()
{
    return seed.AudioCallbackRate();
}

void DaisyBluemchen::StartAdc()
{
    seed.adc.Start();
}

void DaisyBluemchen::ProcessDigitalControls()
{
    encoder.Debounce();
}

void DaisyBluemchen::InitEncoder()
{
    encoder.Init(ENC_A_PIN, ENC_B_PIN, ENC_CLICK_PIN);
}

void DaisyBluemchen::InitControls()
{
    // Configure the ADC channels using the desired pin
    AdcChannelConfig cfg[CTRL_LAST];
    cfg[CTRL_1].InitSingle(KNOB_1_PIN);
    cfg[CTRL_2].InitSingle(KNOB_2_PIN);
    cfg[CTRL_3].InitSingle(CV_1_PIN);
    cfg[CTRL_4].InitSingle(CV_2_PIN);
    // Initialize with the ctrl init struct w/ 2 members
    // Set Oversampling to 32x
    seed.adc.Init(cfg, CTRL_LAST);
    // Make an array of pointers to the ctrls.
    controls[CTRL_1] = &knob1;
    controls[CTRL_2] = &knob2;
    controls[CTRL_3] = &cv1;
    controls[CTRL_4] = &cv2;
    for(int i = 0; i < CTRL_LAST; i++)
    {
        controls[i]->Init(seed.adc.GetPtr(i), seed.AudioCallbackRate());
    }
}
void DaisyBluemchen::InitMidi()
{
    MidiUartHandler::Config midi_config;
    midi.Init(midi_config);
}
void DaisyBluemchen::InitDisplay()
{
    OledDisplay<SSD130xI2c64x32Driver>::Config display_config;
    display_config.driver_config.transport_config.Defaults();
    display.Init(display_config);
    display.Fill(false);
    display.Update();
}