/*
  bluemchen_csound.cpp:

  Based on daisy_pod_midi.cpp from Csound.

  Copyright (C) 2025 V Lazzarini
  Copyright (C) 2026 T Miwa

  This file is derived from Csound.

  Modified by Tetsuya Miwa.
  Changes made in 2026.

  SPDX-License-Identifier: LGPL-2.1-or-later

  This file is free software; you can redistribute it
  and/or modify it under the terms of the GNU Lesser General Public
  License as published by the Free Software Foundation; either
  version 2.1 of the License, or (at your option) any later version.

  This file is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU Lesser General Public License for more details.

  You should have received a copy of the GNU Lesser General Public
  License along with Csound; if not, write to the Free Software
  Foundation, Inc., 31 Milk Street, #960789, Boston, MA, 02196, USA
*/

#include "daisy_bluemchen.h"
#include "bluemchen_csound.h"
#include "midiBuffer.h"
#include "fatfs.h"
#include <csound.h>
#include <csound_files.h>
#include <soundfile.h>
#include <plugin.h>
#include <string>
#include <vector>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>

using namespace daisy;

namespace {

// ---- WAV file I/O layer ----
// Reads and writes WAV files on the SD card as Csound sndfile callbacks

SdmmcHandler sdmmc;
FatFSInterface fatfs_if;

struct WavIoHandle {
  FIL      file;
  bool     writing;
  uint16_t channels;
  uint16_t bits_per_sample;
  uint32_t sample_rate;
  uint32_t data_offset;
  uint32_t data_size;
  uint32_t bytes_per_frame;
  std::vector<uint8_t> io_buffer;
};

constexpr uint32_t kWavHeaderSize = 44;

bool IsUnsafePath(const char* path)
{
  if(path == nullptr)
    return true;
  return std::strstr(path, "..") != nullptr;
}

bool BuildSdPath(const char* in_path, char* out_path, size_t out_size)
{
  if(IsUnsafePath(in_path))
    return false;

  // We mount SD to '/', so relative paths already point to SD root.
  const char* src = in_path;
  while(*src == '/')
  {
    src++;
  }

  if(*src == '\0')
  {
    return false;
  }

  int written = std::snprintf(out_path, out_size, "%s", src);
  return written > 0 && static_cast<size_t>(written) < out_size;
}

void WriteLe16(uint8_t* dst, uint16_t v)
{
  dst[0] = static_cast<uint8_t>(v & 0xFFu);
  dst[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
}

void WriteLe32(uint8_t* dst, uint32_t v)
{
  dst[0] = static_cast<uint8_t>(v & 0xFFu);
  dst[1] = static_cast<uint8_t>((v >> 8) & 0xFFu);
  dst[2] = static_cast<uint8_t>((v >> 16) & 0xFFu);
  dst[3] = static_cast<uint8_t>((v >> 24) & 0xFFu);
}

uint16_t ReadLe16(const uint8_t* src)
{
  return static_cast<uint16_t>(src[0] | (static_cast<uint16_t>(src[1]) << 8));
}

uint32_t ReadLe32(const uint8_t* src)
{
  return static_cast<uint32_t>(src[0]) | (static_cast<uint32_t>(src[1]) << 8)
       | (static_cast<uint32_t>(src[2]) << 16)
       | (static_cast<uint32_t>(src[3]) << 24);
}

// The bucket detection in filebit() (Csound OOps/sndinfUG.c) assumes the
// SF_FORMAT_SUBMASK values of upstream libsndfile (1=S8,2=S16,3=S24,4=S32,5=U8,6=FLOAT,7=DOUBLE).
// The AE_* constants defined by this build's soundfile.h fallback
// (AE_SHORT=20, AE_24INT=30...) do not match that assumption, so compatible values
// are defined directly here to make the filebit() display correct.
constexpr int32_t kSflibEncPcm16 = 2;
constexpr int32_t kSflibEncPcm24 = 3;

MYFLT DecodePcmSample(const uint8_t* p, uint16_t bits_per_sample)
{
  if(bits_per_sample == 24u)
  {
    int32_t v = static_cast<int32_t>(p[0]) | (static_cast<int32_t>(p[1]) << 8)
              | (static_cast<int32_t>(p[2]) << 16);
    if(v & 0x00800000)
      v |= static_cast<int32_t>(0xFF000000u); // 24->32bit sign extension
    return static_cast<MYFLT>(v) / 8388608.0f; // 2^23, matches the libsndfile 24-bit normalization factor
  }
  const int16_t v = static_cast<int16_t>(ReadLe16(p));
  return static_cast<MYFLT>(v) / 32768.0f; // 2^15
}

void EncodePcmSample(uint8_t* p, MYFLT sample, uint16_t bits_per_sample)
{
  const float clipped = std::max(-1.0f, std::min(1.0f, static_cast<float>(sample)));
  if(bits_per_sample == 24u)
  {
    const int32_t v = static_cast<int32_t>(clipped * 8388607.0f); // 2^23-1
    p[0] = static_cast<uint8_t>(v & 0xFF);
    p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF);
    return;
  }
  WriteLe16(p, static_cast<uint16_t>(static_cast<int16_t>(clipped * 32767.0f)));
}

bool WriteWavHeader(WavIoHandle* h)
{
  if(h == nullptr)
    return false;

  uint8_t header[kWavHeaderSize] = {0};
  const uint32_t byte_rate       = h->sample_rate * h->bytes_per_frame;

  std::memcpy(&header[0], "RIFF", 4);
  WriteLe32(&header[4], 36u + h->data_size);
  std::memcpy(&header[8], "WAVE", 4);
  std::memcpy(&header[12], "fmt ", 4);
  WriteLe32(&header[16], 16u);                 // PCM fmt chunk size
  WriteLe16(&header[20], 1u);                  // PCM format
  WriteLe16(&header[22], h->channels);
  WriteLe32(&header[24], h->sample_rate);
  WriteLe32(&header[28], byte_rate);
  WriteLe16(&header[32], h->bytes_per_frame);
  WriteLe16(&header[34], h->bits_per_sample);
  std::memcpy(&header[36], "data", 4);
  WriteLe32(&header[40], h->data_size);

  if(f_lseek(&h->file, 0) != FR_OK)
    return false;

  UINT bytes_written = 0;
  if(f_write(&h->file, header, sizeof(header), &bytes_written) != FR_OK)
    return false;

  return bytes_written == sizeof(header);
}

bool ParseWavHeader(WavIoHandle* h, SFLIB_INFO* info)
{
  if(h == nullptr || info == nullptr)
    return false;

  uint8_t header[kWavHeaderSize] = {0};
  UINT    bytes_read             = 0;
  if(f_read(&h->file, header, sizeof(header), &bytes_read) != FR_OK)
    return false;
  if(bytes_read != sizeof(header))
    return false;

  if(std::memcmp(&header[0], "RIFF", 4) != 0
     || std::memcmp(&header[8], "WAVE", 4) != 0
     || std::memcmp(&header[12], "fmt ", 4) != 0
     || std::memcmp(&header[36], "data", 4) != 0)
  {
    return false;
  }

  const uint16_t audio_format    = ReadLe16(&header[20]);
  const uint16_t channels        = ReadLe16(&header[22]);
  const uint32_t sample_rate     = ReadLe32(&header[24]);
  const uint16_t bits_per_sample = ReadLe16(&header[34]);
  const uint32_t data_size       = ReadLe32(&header[40]);

  if(audio_format != 1u || (bits_per_sample != 16u && bits_per_sample != 24u)
     || channels == 0u)
    return false;

  h->channels        = channels;
  h->sample_rate     = sample_rate;
  h->bits_per_sample = bits_per_sample;
  h->data_offset     = kWavHeaderSize;
  h->data_size       = data_size;
  h->bytes_per_frame = static_cast<uint32_t>(channels) * (bits_per_sample / 8u);

  info->channels   = static_cast<int32_t>(channels);
  info->samplerate = static_cast<int32_t>(sample_rate);
  info->frames     = static_cast<long>(data_size / h->bytes_per_frame);
  info->format     = TYPE2SF(TYP_WAV)
                  | FORMAT2SF(bits_per_sample == 24u ? kSflibEncPcm24 : kSflibEncPcm16);

  return f_lseek(&h->file, h->data_offset) == FR_OK;
}

void* SndfileOpenCb(CSOUND* cs, const char* path, int32_t mode, SFLIB_INFO* sfinfo)
{
  (void)cs;
  if(path == nullptr || sfinfo == nullptr)
    return nullptr;

  char sd_path[256] = {0};
  if(!BuildSdPath(path, sd_path, sizeof(sd_path)))
    return nullptr;

  WavIoHandle* h = new WavIoHandle{};

  if(mode == SFM_READ)
  {
    if(f_open(&h->file, sd_path, FA_READ) != FR_OK)
    {
      delete h;
      return nullptr;
    }
    h->writing = false;
    if(!ParseWavHeader(h, sfinfo))
    {
      f_close(&h->file);
      delete h;
      return nullptr;
    }
    return h;
  }

  if(mode == SFM_WRITE)
  {
    if(sfinfo->channels <= 0 || sfinfo->samplerate <= 0)
    {
      delete h;
      return nullptr;
    }

    const uint16_t bits_per_sample = SF2FORMAT(sfinfo->format) == AE_24INT ? 24u : 16u;

    h->writing         = true;
    h->channels        = static_cast<uint16_t>(sfinfo->channels);
    h->bits_per_sample = bits_per_sample;
    h->sample_rate     = static_cast<uint32_t>(sfinfo->samplerate);
    h->data_offset     = kWavHeaderSize;
    h->data_size       = 0u;
    h->bytes_per_frame = static_cast<uint32_t>(h->channels) * (bits_per_sample / 8u);

    if(f_open(&h->file, sd_path, FA_CREATE_ALWAYS | FA_WRITE) != FR_OK)
    {
      delete h;
      return nullptr;
    }

    if(!WriteWavHeader(h))
    {
      f_close(&h->file);
      delete h;
      return nullptr;
    }

    if(f_lseek(&h->file, h->data_offset) != FR_OK)
    {
      f_close(&h->file);
      delete h;
      return nullptr;
    }

    sfinfo->format = TYPE2SF(TYP_WAV)
                  | FORMAT2SF(bits_per_sample == 24u ? kSflibEncPcm24 : kSflibEncPcm16);
    return h;
  }

  delete h;
  return nullptr;
}

int32_t SndfileCloseCb(CSOUND* cs, void* userdata)
{
  (void)cs;
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr)
    return -1;

  if(h->writing)
  {
    h->data_size = f_size(&h->file) > h->data_offset
               ? static_cast<uint32_t>(f_size(&h->file) - h->data_offset)
               : 0u;
    if(!WriteWavHeader(h))
    {
      f_close(&h->file);
      delete h;
      return -1;
    }
  }

  f_close(&h->file);
  delete h;
  return 0;
}

int64_t SndfileReadFrames(CSOUND* cs, void* userdata, MYFLT* out, int64_t frames) //frames = number of frames to read (1 frame = 1 sample for each channel)

{
  (void)cs;
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr || out == nullptr || frames <= 0 || h->writing)
    return 0;

  const uint32_t bytes_per_sample = h->bits_per_sample / 8u; //16bit=2, 24bit=3
  const int64_t total_samples = frames * h->channels;
  const size_t needed_bytes = static_cast<size_t>(total_samples) * bytes_per_sample;
  if(h->io_buffer.size() < needed_bytes)
  {
    h->io_buffer.resize(needed_bytes); //allocate the read buffer. io_buffer is a raw byte array (uint8_t)
  }

  UINT requested_bytes = static_cast<UINT>(needed_bytes);
  UINT bytes_read      = 0;
  if(f_read(&h->file, h->io_buffer.data(), requested_bytes, &bytes_read) != FR_OK)
  {
    return 0;
  }

  //read the data and store in h->io_buffer. bytes_read is the number of bytes read
  const int64_t samples_read = static_cast<int64_t>(bytes_read / bytes_per_sample); //number of samples read (stereo is twice mono)
  for(int64_t i = 0; i < samples_read; ++i)
  {
    out[i] = DecodePcmSample(&h->io_buffer[static_cast<size_t>(i) * bytes_per_sample],
                             h->bits_per_sample);
    //for stereo: out[0] = L0, out[1] = R0, out[2] = L1, out[3] = R1, ...
  }
  return samples_read / h->channels; //divide by the channel count to return the net number of frames
}

int64_t SndfileWriteFrames(CSOUND* cs, void* userdata, MYFLT* in, int64_t frames)
{
  (void)cs;
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr || in == nullptr || frames <= 0 || !h->writing)
    return 0;

  const uint32_t bytes_per_sample = h->bits_per_sample / 8u;
  const int64_t total_samples = frames * h->channels;
  const size_t needed_bytes = static_cast<size_t>(total_samples) * bytes_per_sample;
  if(h->io_buffer.size() < needed_bytes)
  {
    h->io_buffer.resize(needed_bytes);
  }

  for(int64_t i = 0; i < total_samples; ++i)
  {
    EncodePcmSample(&h->io_buffer[static_cast<size_t>(i) * bytes_per_sample],
                     in[i],
                     h->bits_per_sample);
  }

  UINT bytes_written = 0;
  if(f_write(&h->file,
         h->io_buffer.data(),
         static_cast<UINT>(needed_bytes),
         &bytes_written)
     != FR_OK)
  {
    return 0;
  }

  h->data_size += bytes_written;
  return (bytes_written / bytes_per_sample) / h->channels;
}

int64_t SndfileReadSamples(CSOUND* cs, void* userdata, MYFLT* out, int64_t samples)
{
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr || h->channels == 0)
    return 0;
  const int64_t frames = samples / h->channels;
  return SndfileReadFrames(cs, userdata, out, frames) * h->channels;
}

int64_t SndfileWriteSamples(CSOUND* cs, void* userdata, MYFLT* in, int64_t samples)
{
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr || h->channels == 0)
    return 0;
  const int64_t frames = samples / h->channels;
  return SndfileWriteFrames(cs, userdata, in, frames) * h->channels;
}

int64_t SndfileSeekCb(CSOUND* cs, void* userdata, int64_t offset, int32_t whence)
{
  (void)cs;
  auto* h = static_cast<WavIoHandle*>(userdata);
  if(h == nullptr || h->bytes_per_frame == 0)
    return -1;

  int64_t frame_count = static_cast<int64_t>(h->data_size / h->bytes_per_frame);
  int64_t target      = 0;

  if(whence == SEEK_SET)
    target = offset;
  else if(whence == SEEK_CUR)
  {
    int64_t cur = static_cast<int64_t>((f_tell(&h->file) - h->data_offset)
                       / h->bytes_per_frame);
    target = cur + offset;
  }
  else if(whence == SEEK_END)
    target = frame_count + offset;
  else
    return -1;

  if(target < 0)
    target = 0;
  if(target > frame_count)
    target = frame_count;

  const FSIZE_t pos = h->data_offset + static_cast<FSIZE_t>(target * h->bytes_per_frame);
  if(f_lseek(&h->file, pos) != FR_OK)
  {
    return -1;
  }
  return target;
}

int32_t SndfileSetStringCb(CSOUND* cs, void* sndfile, int32_t str_type, const char* str)
{
  (void)cs;
  (void)sndfile;
  (void)str_type;
  (void)str;
  return 0;
}

const char* SndfileStrErrorCb(CSOUND* cs, void* sndfile)
{
  (void)cs;
  (void)sndfile;
  return "SD WAV I/O error";
}

int32_t SndfileCommandCb(CSOUND* cs, void* sndfile, int32_t cmd, void* data, int32_t datasize)
{
  (void)cs;
  (void)sndfile;
  (void)cmd;
  (void)data;
  (void)datasize;
  return 0;
}

// Initializes the SD card, mounts FatFS, and returns the f_mount result (FRESULT) as is.
// - FR_OK        : mount succeeded
// - FR_NOT_READY : no card inserted, or it cannot be initialized (cannot communicate with the card)
// - others       : communicated with the card, but the FAT is invalid, a read error occurred, etc.
// (SdmmcHandler::Init only writes settings and always returns OK, so its return value is not used for detection)
FRESULT InitSdCard()
{
  SdmmcHandler::Config sd_cfg;
  sd_cfg.Defaults();
  sd_cfg.width = SdmmcHandler::BusWidth::BITS_1;
  sd_cfg.speed = SdmmcHandler::Speed::STANDARD;
  sdmmc.Init(sd_cfg);

  FatFSInterface::Config fsi_cfg;
  fsi_cfg.media = FatFSInterface::Config::MEDIA_SD;
  fatfs_if.Init(fsi_cfg);

  return f_mount(&fatfs_if.GetSDFileSystem(), "/", 1);
}

void RegisterSndfileCallbacks(CSOUND* cs)
{
  SNDFILE_CALLBACKS callbacks = {};
  callbacks.SndfileOpen         = SndfileOpenCb;
  callbacks.SndfileClose        = SndfileCloseCb;
  callbacks.SndfileWrite        = SndfileWriteFrames;
  callbacks.SndfileRead         = SndfileReadFrames;
  callbacks.SndfileWriteSamples = SndfileWriteSamples;
  callbacks.SndfileReadSamples  = SndfileReadSamples;
  callbacks.SndfileSeek         = SndfileSeekCb;
  callbacks.SndfileSetString    = SndfileSetStringCb;
  callbacks.SndfileStrError     = SndfileStrErrorCb;
  callbacks.SndfileCommand      = SndfileCommandCb;
  csoundSetSndfileCallbacks(cs, &callbacks);
}

void* OpenSoundFileCb(CSOUND* csound, const char* path, int32_t mode, void* sfinfo_void)
{
  auto* sfinfo = static_cast<SFLIB_INFO*>(sfinfo_void);
  if(sfinfo == nullptr)
  {
    return nullptr;
  }

  // Route legacy host soundfile-open path to the same SD WAV implementation.
  return SndfileOpenCb(csound, path, mode, sfinfo);
}

void OnFileOpen(CSOUND* cs,
                const char* pathname,
                int32_t fileType,
                int32_t writing,
                int32_t temporary)
{
  (void)cs;
  (void)pathname;
  (void)fileType;
  (void)writing;
  (void)temporary;
}

// ---- Basic OLED display settings ----
constexpr uint8_t kOledCharWidth  = 6;
constexpr uint8_t kOledCharHeight = 8;
constexpr uint8_t kOledCols       = 10; // 64px / 6px
constexpr uint8_t kOledRows       = 4;  // 32px / 8px

void DrawTextAt(DaisyBluemchen& hw,
                 uint8_t         row,
                 uint8_t         col,
                 const char*     text,
                 bool            inverted = false)
{
  hw.display.SetCursor(col * kOledCharWidth, row * kOledCharHeight);
  hw.display.WriteString(text, Font_6x8, !inverted);
}

// Logs status during the startup sequence to the OLED
void ShowStage(DaisyBluemchen& hw, const char* line1, const char* line2)
{
  char buf1[kOledCols + 1];
  char buf2[kOledCols + 1];
  std::snprintf(buf1, sizeof(buf1), "%.*s", kOledCols, line1);
  std::snprintf(buf2, sizeof(buf2), "%.*s", kOledCols, line2);

  hw.display.Fill(false);
  DrawTextAt(hw, 0, 0, buf1);
  DrawTextAt(hw, 1, 0, buf2);
  hw.display.Update();
}

// On a fatal error, halts processing and blinks the onboard LED
[[noreturn]] void HaltBlinking(DaisyBluemchen& hw)
{
  while(1)
  {
    hw.seed.SetLed((System::GetNow() & 255) < 128);
  }
}

// Displays the 8 text slots sent from Csound on the OLED
constexpr int kOledSlotCount = 8;

struct OledSlot
{
  int  row      = 0;
  int  col      = 0;
  bool inverted = false;
  char text[kOledCols + 1] = {0};
};

bool OledSlotsEqual(const OledSlot& a, const OledSlot& b)
{
  return a.row == b.row && a.col == b.col && a.inverted == b.inverted
         && std::strcmp(a.text, b.text) == 0;
}

void ReadOledSlot(CSOUND* cs, int index, OledSlot* out)
{
  char row_name[16];
  char col_name[16];
  char inv_name[16];
  char txt_name[16];
  std::snprintf(row_name, sizeof(row_name), "oled%d_row", index);
  std::snprintf(col_name, sizeof(col_name), "oled%d_col", index);
  std::snprintf(inv_name, sizeof(inv_name), "oled%d_inv", index);
  std::snprintf(txt_name, sizeof(txt_name), "oled%d_txt", index);

  out->row      = static_cast<int>(csoundGetControlChannel(cs, row_name, nullptr));
  out->col      = static_cast<int>(csoundGetControlChannel(cs, col_name, nullptr));
  out->inverted = csoundGetControlChannel(cs, inv_name, nullptr) != 0.0;

  // Read the Csound string channel directly and truncate to kOledCols,
  // avoiding buffer overflow since csoundGetStringChannel() has no length parameter.
  // Channel access is sequential in the main loop, so no locking is required.
  char raw_text[kOledCols + 1] = {0};
  STRINGDAT* sdata = nullptr;
  if(csoundGetChannelPtr(cs, reinterpret_cast<void**>(&sdata), txt_name,
                          CSOUND_STRING_CHANNEL | CSOUND_INPUT_CHANNEL) == 0
     && sdata != nullptr && sdata->data != nullptr)
  {
    std::strncpy(raw_text, sdata->data, kOledCols);
  }

  for(size_t i = 0; raw_text[i] != '\0'; ++i)
  {
    const unsigned char c = static_cast<unsigned char>(raw_text[i]);
    if(!std::isprint(c))
      raw_text[i] = ' ';
  }

  if(out->row < 0 || out->row >= kOledRows)
  {
    out->text[0] = '\0';
    return;
  }
  out->col = std::max(0, std::min<int>(out->col, kOledCols - 1));

  const int max_len = kOledCols - out->col;
  std::snprintf(out->text, sizeof(out->text), "%.*s", max_len, raw_text);
}

void DrawOledSlots(DaisyBluemchen& hw, CSOUND* csound)
{
  static uint32_t last_update_ms = 0;
  const uint32_t now_ms = System::GetNow();
  if((now_ms - last_update_ms) < 200)
    return;
  last_update_ms = now_ms;

  OledSlot slots[kOledSlotCount];
  for(int i = 0; i < kOledSlotCount; ++i)
  {
    ReadOledSlot(csound, i, &slots[i]);
  }

  static OledSlot last_slots[kOledSlotCount];
  bool changed = false;
  for(int i = 0; i < kOledSlotCount; ++i)
  {
    if(!OledSlotsEqual(slots[i], last_slots[i]))
    {
      changed = true;
      break;
    }
  }
  if(!changed)
    return;

  hw.display.Fill(false);
  for(int i = 0; i < kOledSlotCount; ++i)
  {
    if(slots[i].text[0] == '\0')
      continue;
    DrawTextAt(hw, slots[i].row, slots[i].col, slots[i].text, slots[i].inverted);
  }
  hw.display.Update();

  for(int i = 0; i < kOledSlotCount; ++i)
  {
    last_slots[i] = slots[i];
  }
}

// ---- Audio ring buffer ----
// A ring buffer that absorbs the timing difference between Csound's per-ksmps processing
// and Daisy's per-AudioCallback processing.

// Target duration held in the ring buffer (milliseconds).
constexpr double kTargetBufferMarginMs = 32.0;

// A lock-free SPSC ring buffer transfers interleaved input samples from AudioCallback
// (producer, audio interrupt) to the main loop (consumer, TryRenderBlock).
// Samples are passed to Csound's spin only when a full ksmps block is
// available. Each side updates its own monotonically increasing position counter, 
// using modulo capacity_ for indexing.
class AudioInputBuffer
{
public:
  void Init(size_t capacity_samples)
  {
    capacity_ = capacity_samples;
    buffer_.assign(capacity_, 0.0f);
    write_pos_.store(0, std::memory_order_relaxed);
    read_pos_.store(0, std::memory_order_relaxed);
  }

  // If there is not enough free space, the whole new input is discarded
  // (so that read_pos_ is never touched from here).
  void Push(const MYFLT* in, size_t count)
  {
    if(capacity_ == 0 || in == nullptr)
      return;

    const size_t w = write_pos_.load(std::memory_order_relaxed);
    const size_t r = read_pos_.load(std::memory_order_acquire);
    if(capacity_ - (w - r) < count)
      return;

    size_t idx = w % capacity_;
    for(size_t i = 0; i < count; ++i)
    {
      buffer_[idx] = in[i];
      if(++idx == capacity_)
        idx = 0;
    }
    write_pos_.store(w + count, std::memory_order_release);
  }

  // If count samples are accumulated, copies them to dst and returns true.
  // Otherwise does nothing and returns false.
  bool Pop(MYFLT* dst, size_t count)
  {
    if(capacity_ == 0)
      return false;

    const size_t r = read_pos_.load(std::memory_order_relaxed);
    const size_t w = write_pos_.load(std::memory_order_acquire);
    if((w - r) < count)
      return false;

    size_t idx = r % capacity_;
    for(size_t i = 0; i < count; ++i)
    {
      dst[i] = buffer_[idx];
      if(++idx == capacity_)
        idx = 0;
    }
    read_pos_.store(r + count, std::memory_order_release);
    return true;
  }

private:
  std::vector<MYFLT>  buffer_;
  size_t              capacity_ = 0;
  std::atomic<size_t> write_pos_{0};
  std::atomic<size_t> read_pos_{0};
};

AudioInputBuffer g_audio_in;

// A ring buffer transfers rendered audio blocks from main loop (producer: TryRenderBlock)
// and AudioCallback (consumer, audio interrupt). State is accessed only through member
// functions; only inter-thread hand-off variables are atomic, while
// play_offset_ remains non-atomic because it is accessed only by AudioCallback.
class AudioOutputBuffer
{
public:
  void Init(size_t queue_blocks, size_t sample_count)
  {
    queue_blocks_ = queue_blocks;
    sample_count_ = sample_count;
    blocks_.assign(queue_blocks_, std::vector<MYFLT>());
    for(auto& block : blocks_)
    {
      block.assign(sample_count_, 0.0f);
    }
  }

  // Renders one ksmps block and pushes it if queue space is available. 
  // Returns false if not initialized or if input is unavailable 
  // when use_silent_input is false. In silent-input mode, missing
  // input is replaced with silence (used for startup pre-rendering).
  bool TryRenderBlock(CSOUND* csound, DaisyBluemchen& hw,
                      bool use_silent_input = false)
  {
    if(sample_count_ == 0)
      return false;

    if(ready_blocks_.load(std::memory_order_acquire) >= queue_blocks_)
      return true;

    MYFLT* spin = csoundGetSpin(csound);
    if(spin != nullptr)
    {
      if(!g_audio_in.Pop(spin, sample_count_))
      {
        if(!use_silent_input)
          return false;
        std::memset(spin, 0, sizeof(MYFLT) * sample_count_);
      }
    }

    const int32_t res = csoundPerformKsmps(csound);
    if(res != 0)
    {
      // In always-running real-time performance, a csoundPerformKsmps failure is regarded as
      // an unrecoverable internal error, so, like other fatal initialization failures,
      // it is shown on the OLED and execution is halted.
      ShowStage(hw, "Cs perform", "failed");
      HaltBlinking(hw);
    }

    const MYFLT* spout = csoundGetSpout(csound);
    const size_t write_idx = write_index_.load(std::memory_order_relaxed);
    std::memcpy(blocks_[write_idx].data(), spout, sizeof(MYFLT) * sample_count_);
    write_index_.store((write_idx + 1u) % queue_blocks_, std::memory_order_release);
    ready_blocks_.fetch_add(1u, std::memory_order_acq_rel);
    return true;
  }

  // Called from the consumer side (AudioCallback, audio interrupt).
  // Writes sample_count samples to out, and fills the part where the queue ran dry with silence.
  void PopInto(AudioHandle::InterleavingOutputBuffer out, size_t sample_count)
  {
    size_t out_pos = 0;

    while(out_pos < sample_count)
    {
      if(ready_blocks_.load(std::memory_order_acquire) == 0)
      {
        break;
      }

      const size_t read_idx = read_index_.load(std::memory_order_relaxed);

      const size_t remain_in_block = sample_count_ > play_offset_
                                         ? (sample_count_ - play_offset_)
                                         : 0;
      if(remain_in_block == 0)
      {
        play_offset_ = 0;
        read_index_.store((read_idx + 1u) % queue_blocks_, std::memory_order_release);
        ready_blocks_.fetch_sub(1u, std::memory_order_acq_rel);
        continue;
      }

      const size_t take = std::min(remain_in_block, sample_count - out_pos);
      std::memcpy(out + out_pos,
                  blocks_[read_idx].data() + play_offset_,
                  sizeof(MYFLT) * take);
      play_offset_ += take;
      out_pos += take;

      if(play_offset_ >= sample_count_)
      {
        play_offset_ = 0;
        read_index_.store((read_idx + 1u) % queue_blocks_, std::memory_order_release);
        ready_blocks_.fetch_sub(1u, std::memory_order_acq_rel);
      }
    }

    if(out_pos < sample_count)
    {
      std::memset(out + out_pos, 0, sizeof(MYFLT) * (sample_count - out_pos));
    }
  }

  size_t queue_blocks() const { return queue_blocks_; }
  size_t ready_blocks() const { return ready_blocks_.load(std::memory_order_acquire); }

private:
  // Number of blocks computed from sr at run time (set in Init() after csoundGetSr is known).
  size_t                           queue_blocks_ = 0;
  std::vector<std::vector<MYFLT>>  blocks_;
  std::atomic<size_t>              write_index_{0};
  std::atomic<size_t>              read_index_{0};
  std::atomic<size_t>              ready_blocks_{0};
  size_t                           sample_count_ = 0;
  // Read offset of the block being played; read and written only inside PopInto().
  size_t                           play_offset_ = 0;
};

AudioOutputBuffer g_audio_out;

void AudioCallback(AudioHandle::InterleavingInputBuffer in,
                   AudioHandle::InterleavingOutputBuffer out,
                   size_t size) {
  // `size` from libDaisy's InterleavingAudioCallback is already the total
  // interleaved sample count for this block (frames * channels), not the
  // per-channel frame count, so it must be used as-is.
  // Input is passed to Csound's spin on the main loop side, so first push it into the input buffer.
  g_audio_in.Push(in, size);
  g_audio_out.PopInto(out, size);
}

SaiHandle::Config::SampleRate HzToSaiSampleRate(double hz)
{
  struct Entry
  {
    double                        hz;
    SaiHandle::Config::SampleRate rate;
  };
  static constexpr Entry kTable[] = {
      {8000.0, SaiHandle::Config::SampleRate::SAI_8KHZ},
      {16000.0, SaiHandle::Config::SampleRate::SAI_16KHZ},
      {32000.0, SaiHandle::Config::SampleRate::SAI_32KHZ},
      {48000.0, SaiHandle::Config::SampleRate::SAI_48KHZ},
      {96000.0, SaiHandle::Config::SampleRate::SAI_96KHZ},
  };

  SaiHandle::Config::SampleRate best      = SaiHandle::Config::SampleRate::SAI_48KHZ;
  double                        best_diff = -1.0;
  for(const auto& entry : kTable)
  {
    const double diff = (hz > entry.hz) ? (hz - entry.hz) : (entry.hz - hz);
    if(best_diff < 0.0 || diff < best_diff)
    {
      best_diff = diff;
      best      = entry.rate;
    }
  }
  return best;
}

// ---- MIDI conversion ----
int32_t close_midi_device(CSOUND *csound, void *userData){
  (void)csound;
  (void)userData;
  return 0;
}

int32_t open_midi_device(CSOUND *csound, void **userData, const char *dev){
  (void)dev;
  *userData = (void *) csoundGetHostData(csound);
  return 0;
}

int32_t read_midi_data(CSOUND *csound, void *userData, unsigned char *mbuf,
                       int32_t nbytes) {
  (void)csound;
  auto midi_buffer = static_cast<MidiBuffer *>(userData);
  if(midi_buffer->isAvailable){
    return midi_buffer->read(mbuf, nbytes);
  }
  return 0;
}

void set_audio_midi_io(CSOUND *csound) {
  csoundSetHostAudioIO(csound);
  csoundSetHostMIDIIO(csound);
  csoundSetExternalMidiInOpenCallback(csound, open_midi_device);
  csoundSetExternalMidiReadCallback(csound, read_midi_data);
  csoundSetExternalMidiInCloseCallback(csound, close_midi_device);
}

std::vector<uint8_t> ConvertMidiEventToBytes(const MidiEvent &event) {
  std::vector<uint8_t> rawBytes;
  uint8_t statusByte = 0;
  bool hasData2 = true;

  switch(event.type) {
  case NoteOff: statusByte = 0x80; break;
  case NoteOn: statusByte = 0x90; break;
  case PolyphonicKeyPressure: statusByte = 0xA0; break;
  case ControlChange: statusByte = 0xB0; break;
  case ProgramChange:
    statusByte = 0xC0;
    hasData2 = false;
    break;
  case ChannelPressure:
    statusByte = 0xD0;
    hasData2 = false;
    break;
  case PitchBend: statusByte = 0xE0; break;
  default:
    // Ignore unsupported messages (e.g. system realtime/common) so we do not
    // emit invalid status/data bytes into Csound's MIDI parser.
    return rawBytes;
  }

  statusByte |= (event.channel & 0x0F);
  rawBytes.push_back(statusByte);
  rawBytes.push_back(event.data[0]);

  if(hasData2) {
    rawBytes.push_back(event.data[1]);
  }

  return rawBytes;
}

}

int main() {

  DaisyBluemchen hw;
  MidiBuffer midi_buffer;
  bool encoder_toggle = false;
  int  encoder_value  = 0;
  const int max_encoder = 1000;
  const int min_encoder = 0;

  hw.Init();

  ShowStage(hw, "SD init", "...");
  const FRESULT sd_res = InitSdCard();
  if(sd_res == FR_NOT_READY)
  {
    // Card not inserted (or cannot be initialized): show a warning for 5 seconds and continue without SD.
    ShowStage(hw, "SD init", "no card");
    System::Delay(5000);
  }
  else if(sd_res != FR_OK)
  {
    // Card present but has a problem (invalid FAT, read error, etc.): halt.
    ShowStage(hw, "SD init", "failed");
    HaltBlinking(hw);
  }

  ShowStage(hw, "Cs create", "...");
  CSOUND* csound = csoundCreate(&midi_buffer, NULL);
  if(!csound)
  {
    ShowStage(hw, "Cs create", "failed");
    HaltBlinking(hw);
  }

  RegisterSndfileCallbacks(csound);
  csoundSetOpenSoundFileCallback(csound, OpenSoundFileCb);
  csoundSetFileOpenCallback(csound, OnFileOpen);
  set_audio_midi_io(csound);
  csoundSetOption(csound, "-n -M0 -dm0");

  ShowStage(hw, "Cs compile", "...");
  const int32_t compile_res = csoundCompileCSD(csound, csd_text.c_str(), 1, 0);
  if(compile_res != 0)
  {
    ShowStage(hw, "Cs compile", "failed");
    HaltBlinking(hw);
  }

  ShowStage(hw, "Cs start", "...");
  const int32_t start_res = csoundStart(csound);
  if(start_res != 0)
  {
    ShowStage(hw, "Cs start", "failed");
    HaltBlinking(hw);
  }

  hw.midi.StartReceive();
  hw.SetAudioBlockSize(csoundGetKsmps(csound));
  hw.SetAudioSampleRate(HzToSaiSampleRate(csoundGetSr(csound)));

  const size_t queue_blocks = std::max<size_t>(
      4,  // Lower limit: the minimum for it to work as a ring buffer even with extreme settings
      static_cast<size_t>(
          std::ceil(kTargetBufferMarginMs * csoundGetSr(csound)
                     / (1000.0 * csoundGetKsmps(csound)))));
  g_audio_out.Init(queue_blocks, csoundGetKsmps(csound) * 2);
  g_audio_in.Init(queue_blocks * csoundGetKsmps(csound) * 2);

  // Pre-render half the queue with silent input to balance startup latency
  // and underrun prevention. Thereafter, one output block is rendered per
  // input block, keeping round-trip latency fixed at about kTargetBufferMarginsMs(ms).
  for(size_t i = 0; i < (g_audio_out.queue_blocks() / 2); ++i)
  {
    if(!g_audio_out.TryRenderBlock(csound, hw, true))
      break;
  }

  hw.StartAdc();
  hw.StartAudio(AudioCallback);
  ShowStage(hw, "Audio", "started");

  while(1){
    // Keep a 2-block safety margin instead of filling the queue completely,
    // reducing rendering frequency. queue_blocks() is always >= 4, preventing underflow.
    while(g_audio_out.ready_blocks() < (g_audio_out.queue_blocks() - 2u))
    {
      if(!g_audio_out.TryRenderBlock(csound, hw))
        break;
    }

    hw.midi.Listen();

    while(hw.midi.HasEvents()) {
      auto msg = hw.midi.PopEvent();
      auto rawBytes = ConvertMidiEventToBytes(msg);
      midi_buffer.write(rawBytes);
    }

    hw.ProcessDigitalControls();
    if(hw.encoder.RisingEdge())
      encoder_toggle = !encoder_toggle;
    encoder_value += hw.encoder.Increment();
    encoder_value  = std::max(min_encoder, std::min(encoder_value, max_encoder));

    csoundSetControlChannel(csound, "etoggle", encoder_toggle ? 1.f : 0.f);
    csoundSetControlChannel(csound, "epressed", hw.encoder.Pressed() ? 1.f : 0.f);
    csoundSetControlChannel(csound, "encoder", (MYFLT) encoder_value);
    csoundSetControlChannel(csound, "etimehold", hw.encoder.TimeHeldMs());
    csoundSetControlChannel(csound, "knob1", hw.knob1.GetRawFloat()); //A1, knob1
    csoundSetControlChannel(csound, "knob2", hw.knob2.GetRawFloat()); //A0, knob2
    csoundSetControlChannel(csound, "cv1", 1.0f - hw.cv1.GetRawFloat()); //A6, cv1
    csoundSetControlChannel(csound, "cv2", 1.0f - hw.cv2.GetRawFloat()); //A3, cv2

    DrawOledSlots(hw, csound);
  }
  return 0;
}

