#ifndef BLUEMCHEN_CSOUND_H
#define BLUEMCHEN_CSOUND_H

#include <string>

std::string csd_text = R"csd(
<CsoundSynthesizer>
/*
knob_cv_test.csd
knob/CV input test without audio output

Values of knobs and CVS are displayed in OLED

Copyright (C) 2026 Tetsuya Miwa
SPDX-License-Identifier: CC0-1.0
*/
<CsOptions>
-odac
</CsOptions>
<CsInstruments>
sr = 48000
ksmps = 64
nchnls = 2
0dbfs  = 1

;row.col:default to 0
chnset 0, "oled0_row"
chnset 1, "oled1_row"
chnset 2, "oled2_row"
chnset 3, "oled3_row"

instr 1
kknob1 chnget "knob1"
kknob2 chnget "knob2"
kcv1   chnget "cv1"   ;bipolar input: -5V~+5V -> 0~1
kcv2   chnget "cv2"   ;bipolar input: -5V~+5V -> 0~1
kenc   chnget "encoder"

/*
BluemchenCsound does not use the built-in low-pass filter for the ADC provided by libDaisy.
Consequently, you may notice fluctuations in the knob and CV values.
You can apply a low-pass filter in Csound to smooth them out.

For example:
lag(kvar, 0.02)
*/

Stxt0 sprintfk "Knb1:%5.3f", kknob1
Stxt1 sprintfk "Knb2:%5.3f", kknob2
Stxt2 sprintfk "CV1 :%5.3f", kcv1
Stxt3 sprintfk "CV2 :%5.3f", kcv2

chnset Stxt0, "oled0_txt"
chnset Stxt1, "oled1_txt"
chnset Stxt2, "oled2_txt"
chnset Stxt3, "oled3_txt"
endin

schedule(1,0,-1)
</CsInstruments>
<CsScore>
</CsScore>
</CsoundSynthesizer>
)csd";
#endif
