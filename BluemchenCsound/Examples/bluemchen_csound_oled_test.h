#ifndef BLUEMCHEN_CSOUND_H
#define BLUEMCHEN_CSOUND_H

#include <string>

std::string csd_text = R"csd(
<CsoundSynthesizer>
/*
oled_test.csd
OLED test without audio output

8 named channels for OLED(oled0 ~ oled7)
row:0-3
col:0-9

Copyright (C) 2026 Tetsuya Miwa
SPDX-License-Identifier: CC0-1.0
*/
<CsOptions>
</CsOptions>
<CsInstruments>
sr     = 48000
ksmps  = 64
nchnls = 2
0dbfs  = 1

chnset "*",      "oled0_txt"
chnset "*",      "oled1_txt"
chnset "Csound", "oled2_txt"
chnset 1,        "oled2_inv" /*1:inverted display*/

chnset 0,        "oled0_row"
chnset 2,        "oled1_row"

instr 1
kcol0, krow2, kcol2 init 0

if metro(4) == 1 then
  kcol0 = (kcol0 + 1) % 10
  kcol1 = (kcol0 + 5) % 10
endif

;Refresh rate of OLED is limited to at most once every 200 ms.
;Updating data at a higher rate will have no effect.
if metro(5) == 1 then
    krow2 = mirror(krow2 + int(random:k(0, 3)) - 1, 0, 3)
    kcol2 = mirror(kcol2 + int(random:k(0, 3)) - 1, 0, 9)
endif

chnset kcol0, "oled0_col"
chnset kcol1, "oled1_col"

chnset krow2, "oled2_row"
chnset kcol2, "oled2_col"
endin

schedule(1,0,-1)
</CsInstruments>
<CsScore>
</CsScore>
</CsoundSynthesizer>
)csd";
#endif
