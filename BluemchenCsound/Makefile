# Based on DaisyPodSynth/Makefile from the Csound repository
# (https://github.com/csound/csound)
#
# Copyright (C) 2026 Tetsuya Miwa
#
# SPDX-License-Identifier: LGPL-2.1-or-later

APP_TYPE = BOOT_QSPI
LDFLAGS += -u _printf_float

# Project Name
TARGET = BluemchenCsound

# Sources
# Note: daisy_bluemchen.cpp is a custom hardware class for kxmx_bluemchen. This should be added here to be compiled.
CPP_SOURCES = bluemchen_csound.cpp daisy_bluemchen.cpp

# Required for FatFS symbols used by SD card file I/O.
USE_FATFS = 1

# Library Locations
LIBDAISY_DIR = ../../libDaisy/
DAISYSP_DIR = ../../DaisySP/

# Csound Library and Include Locations
CSOUND_INCLUDE_DIR = ../../include/csound
CSOUND_LIB_DIR     = ../../lib

# Full path to the Csound static library
CSOUND_STATIC_LIB = $(CSOUND_LIB_DIR)/libcsound.a

# Add to the existing flags
C_INCLUDES += -I$(CSOUND_INCLUDE_DIR)
LIBS += $(CSOUND_STATIC_LIB)
LIBDIR  += -L$(CSOUND_LIB_DIR)

# Use Bootloader v5.4
# BOOT_BIN = $(shell pwd)/../dsy_bootloader_v5_4.bin
BOOT_BIN = ../dsy_bootloader_v5_4.bin

# Use Custom Linker Script
# LDSCRIPT = $(shell pwd)/../STM32H750IB_qspi_custom.lds
LDSCRIPT = ../STM32H750IB_qspi_custom.lds

# Core location, and generic Makefile.
SYSTEM_FILES_DIR = $(LIBDAISY_DIR)/core
include $(SYSTEM_FILES_DIR)/Makefile

