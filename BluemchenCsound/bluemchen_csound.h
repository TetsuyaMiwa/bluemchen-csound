#ifndef BLUEMCHEN_CSOUND_H
#define BLUEMCHEN_CSOUND_H

#include <string>

std::string csd_text = R"csd(
<CsoundSynthesizer>
/*
midi_test.csd
Band limited, analog modeled oscillator.

Encoder  : Selects waveform
Knob1/CV1: Detunes one of two oscillators
Knob2/CV2: Modulates pulse width for square/PWM or the saw/ramp character for tri/saw
MIDI     : Controls note and pitch bend (MIDI channel=1)

Copyright (C) 2026 Tetsuya Miwa
SPDX-License-Identifier: CC0-1.0
*/
<CsOptions>
-odac
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 160
nchnls = 2
0dbfs  = 1

gasig init 0

massign 1, 1  ;Assign MIDI ch 1 to instr 1
maxalloc 1, 6 ;Limit to 6 instances to avoid level over

gSwave[] init 3
gSwave[0] = "saw"
gSwave[1] = "square/PWM"
gSwave[2] = "tri/saw"

chnset "Oscillator", "oled0_txt"

chnset 1, "oled1_row"
chnset gSwave[0], "oled1_txt"

gkwave init 1
gkpw   init 0.5
gkdet  init 0

instr 1
kfreq cpsmidib 12
kenv madsr 0.01, .1, .6, 0.1
asig1 vco 1, kfreq, i(gkwave), gkpw, -1
asig2 vco 1, kfreq * (1 + gkdet/100), i(gkwave), gkpw, -1
gasig += kenv * (asig1 + asig2) * 0.1
endin

instr 2
kknob1 chnget "knob1"
kknob2 chnget "knob2"
kcv1   chnget "cv1"   ;bipolar input: -5V~+5V -> 0~1
kcv2   chnget "cv2"
kenc   chnget "encoder"

kknob1 = lag(kknob1, 0.02)
kknob2 = lag(kknob2, 0.02)
kcv1 = lag(kcv1, 0.02)
kcv2 = lag(kcv2, 0.02)

gkdet = 2 * (kknob1 - 0.5) + 2 * (kcv1 - 0.5)
gkpw = limit((kknob2 - 0.5) + (kcv2 - 0.5), -0.5, 0.5) + 0.5

if changed2(kenc) == 1 && kenc <= 2 then
	gkwave = kenc + 1
	chnsetks gSwave[kenc], "oled1_txt"
endif

outall tanh(gasig)
clear gasig
endin

schedule(2,0,-1)
</CsInstruments>
<CsScore>
</CsScore>
</CsoundSynthesizer>
)csd";
#endif
