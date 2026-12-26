#ifndef BLUEMCHEN_CSOUND_H
#define BLUEMCHEN_CSOUND_H

#include <string>

std::string csd_text = R"csd(
<CsoundSynthesizer>
/*
encoder_test.csd
Encoder test without audio output

row0:Displays encoder value (0-1000)
row1:Toggles display inversion by pressing the encoder
row2:Displays "Pressed" when encoder is pressed
row3:Displays how long the button is pressed (msec)
*/
<CsOptions>
</CsOptions>
<CsInstruments>

sr     = 48000
ksmps  = 64
nchnls = 2
0dbfs  = 1

;row.col:default to 0
chnset 0, "oled0_row"
chnset 1, "oled1_row"
chnset 2, "oled2_row"
chnset 3, "oled3_row"

chnset "toggle", "oled1_txt"

instr 1
ketoggle   = chnget("etoggle")
kencoder   = chnget("encoder")
kepressed  = chnget("epressed")
ketimehold = chnget("etimehold")

if changed2(kencoder) == 1 then ;
  Stxt0 sprintfk "%d", kencoder
  chnset Stxt0, "oled0_txt"
endif

if changed2(ketoggle) == 1 then ;ketoggle:0, 1
  chnset ketoggle, "oled1_inv"
endif

if kepressed == 1 then ;0:not pressed, 1:pressed
  chnset "Pressed", "oled2_txt"
  Stxt3 sprintfk "%d", ketimehold
  chnset Stxt3, "oled3_txt"
else
  chnset "", "oled2_txt"
  chnset "", "oled3_txt"
endif

endin

schedule(1,0,-1)
</CsInstruments>
<CsScore>

</CsScore>
</CsoundSynthesizer>
)csd";
#endif
