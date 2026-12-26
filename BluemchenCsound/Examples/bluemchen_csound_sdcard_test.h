#ifndef BLUEMCHEN_CSOUND_H
#define BLUEMCHEN_CSOUND_H

#include <string>

std::string csd_text = R"csd(
<CsoundSynthesizer>
/*
sddcard_test.csd
Recording/playing wav file on SD card

Encoder: Switches mode (REC, PLAY)
Encoder toggle: Starts REC/PLAY for 5 sec

sdcard_test.wav(16bit, 48k, stereo) is created in the SD card

Copyright (C) 2026 Tetsuya Miwa
SPDX-License-Identifier: CC0-1.0
*/
<CsOptions>
</CsOptions>
<CsInstruments>
sr     = 48000
ksmps  = 32
nchnls = 2
0dbfs  = 1

chnset 0, "oled0_row"
chnset 1, "oled1_row"
chnset 1, "oled1_inv"

gaL, gaR init 0

instr 1 ;recording wav file in SD card
Sfile strget p4
fout Sfile, 14, gaL, gaR ;16 bits WAV with header
endin
/*
Noise may occur during recording. This is mainly because opening files on the SD card can take time, causing delays that exceed the buffer capacity.
*/

instr 2 ;playing wav file in SD card
Sfile strget p4
aL, aR diskin2 Sfile, 1
outs aL, aR
endin

instr 100
Smode[] init 2
Smode[0] = "REC mode"
Smode[1] = "PLAY mode"

Sstatus[] init 3
Sstatus[0] = ""
Sstatus[1] = "recording"
Sstatus[2] = "playing"

kmode, kstatus init 0
Sfile strget p4

gaL, gaR inch 1, 2
outs gaL, gaR

kencoder   = chnget("encoder")
ketoggle   = chnget("etoggle")

if changed2(kencoder) == 1 then
  kmode = 1 - kmode
endif

kstatus = active:k(1) + active:k(2) * 2

if changed2(ketoggle) == 1 then
  /*Start rec/play only when no recording/playin is ongoing*/
  if kmode = 0 && kstatus == 0 then
    schedulek(1, 0, 5, Sfile)  /*schedule rec instr (5 sec)*/
  elseif kmode = 1 && kstatus == 0 then
    schedulek(2, 0, 5, Sfile)  /*schedule play instr (5 sec)*/
  endif
endif

chnset Smode[kmode], "oled0_txt"
chnset Sstatus[kstatus], "oled1_txt"
endin

schedule(100, 0, -1, "sdcard_test.wav")
</CsInstruments>
<CsScore>
</CsScore>
</CsoundSynthesizer>
)csd";
#endif
