# Copyright 2013 Olivier Gillet.
# 
# Author: Olivier Gillet (ol.gillet@gmail.com)
# 
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
# 
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
# 
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
# 
# See http://creativecommons.org/licenses/MIT/ for more information.

# System specifications
F_CRYSTAL      = 8000000L
F_CPU          = 72000000L
SYSCLOCK       = SYSCLK_FREQ_72MHz
FAMILY         = f10x
DENSITY        = md
MEMORY_MODE    = flash
# USB            = enabled

APPLICATION    = TRUE
BOOTLOADER     = peaks_bootloader

# Preferred upload command
UPLOAD_COMMAND  = upload_combo_jtag

# Packages to build
TARGET         = peaks
PACKAGES       = peaks \
		peaks/drivers \
		peaks/drums \
		peaks/modulations \
		peaks/number_station \
		peaks/pulse_processor \
		stmlib/utils \
		stmlib/system
RESOURCES      = peaks/resources

TOOLCHAIN_PATH ?= /usr/local/arm-4.8.3/

include stmlib/makefile.inc

# The application must end before the calibration page: stmlib
# Storage<0x801c000, 1> places calibration at 0x0801BC00-0x0801BFFF, but the
# linker script lets the application grow to 112 KB. Flashing an oversized
# image would erase the calibration data.
# 97280 = 0x0801BC00 - 0x08004000 (application start)
PEAKS_MAX_APP_SIZE = 97280

# Checked before producing the .hex/.bin, so that make, make upload and
# make wav are all covered. On failure, stale images are deleted so that an
# old, valid-looking file cannot be flashed by mistake.
$(TARGET_HEX) $(TARGET_BIN): | check_app_size

.PHONY: check_app_size
check_app_size: $(TARGET_ELF)
	@size=$$($(TOOLCHAIN_BIN)arm-none-eabi-size $(TARGET_ELF) | \
	  awk 'NR==2 {print $$1 + $$2}'); \
	if [ $$size -gt $(PEAKS_MAX_APP_SIZE) ]; then \
	  echo "ERROR: application is $$size bytes, max $(PEAKS_MAX_APP_SIZE):" \
	       "flashing it would overwrite the calibration data."; \
	  rm -f $(TARGET_HEX) $(TARGET_BIN); \
	  exit 1; \
	fi; \
	echo "Application size OK: $$size of $(PEAKS_MAX_APP_SIZE) bytes" \
	     "($$(( $(PEAKS_MAX_APP_SIZE) - $$size )) free)."

# Rule for building the firmware update file
wav:  $(TARGET_BIN)
	python stm_audio_bootloader/fsk/encoder.py \
		-s 48000 -b 16 -n 8 -z 4 -p 256 \
		$(TARGET_BIN)
