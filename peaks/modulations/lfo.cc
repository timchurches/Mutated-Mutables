// Copyright 2013 Olivier Gillet, 2015 Tim Churches
//
// Author: Olivier Gillet (ol.gillet@gmail.com)
// Modifications: Tim Churches (tim.churches@gmail.com)
// Modifications may be determined by examining the differences between the last commit
// by Olivier Gillet (pichenettes) and the HEAD commit at
// https://github.com/timchurches/Mutated-Mutables/tree/master/peaks
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
//
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// LFO.

#include "peaks/modulations/lfo.h"

#include <cstdio>

#include "stmlib/utils/dsp.h"
#include "stmlib/utils/random.h"

#include "peaks/resources.h"

namespace peaks {

const uint16_t kSlopeBits = 12;
const uint32_t kSyncCounterMaxTime = 8 * 48000;

using namespace stmlib;

void Lfo::Init() {
  rate_ = 0;
  shape_ = LFO_SHAPE_SQUARE;
  parameter_ = 0;
  reset_phase_ = 0;
  sync_ = false;
  previous_parameter_ = 32767;
  sync_counter_ = kSyncCounterMaxTime;
  level_ = 32767;
  pattern_predictor_.Init();
}

const int16_t presets[7][2] = {
  { LFO_SHAPE_SINE, 0 },
  { LFO_SHAPE_TRIANGLE, 0 },
  { LFO_SHAPE_TRIANGLE, 32767 },
  { LFO_SHAPE_SQUARE, 0 },
  { LFO_SHAPE_STEPS, 0 },
  { LFO_SHAPE_NOISE, -32767 },
  { LFO_SHAPE_NOISE, 32767 },
};

void Lfo::set_shape_parameter_preset(uint16_t value) {
  value = (value >> 8) * 7 >> 8;
  set_shape(static_cast<LfoShape>(presets[value][0]));
  set_parameter(presets[value][1]);
}

void Lfo::Process(const GateFlags* gate_flags, int16_t* out, size_t size) {
  if (!sync_) {
    int32_t a = lut_lfo_increments[rate_ >> 8];
    int32_t b = lut_lfo_increments[(rate_ >> 8) + 1];
    phase_increment_ = a + (((b - a) >> 1) * (rate_ & 0xff) >> 7);
  }
  while (size--) {
    ++sync_counter_;
    GateFlags gate_flag = *gate_flags++;
    if (gate_flag & GATE_FLAG_RISING) {
      bool reset_phase = true;
      if (sync_) {
        if (sync_counter_ < kSyncCounterMaxTime) {
          uint32_t period = 0;
          if (gate_flag & GATE_FLAG_FROM_BUTTON) {
            period = sync_counter_;
          } else if (sync_counter_ < 1920) {
            period = (3 * period_ + sync_counter_) >> 2;
            reset_phase = false;
          } else {
            period = pattern_predictor_.Predict(sync_counter_);
          }
          if (period != period_) {
            period_ = period;
            phase_increment_ = 0xffffffff / period_;
          }
        }
        sync_counter_ = 0;
      }
      if (reset_phase) {
        phase_ = reset_phase_;
      }
    }
    phase_ += phase_increment_;
    int32_t sample = (this->*compute_sample_fn_table_[shape_])();
    *out++ = sample * level_ >> 15;
  }
}

int16_t Lfo::ComputeSampleSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  if (parameter_ > 0) {
    int32_t wf_balance = parameter_;
    int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
    int32_t original = sine;
    int32_t folded = Interpolate1022(
        wav_fold_sine, original * wf_gain + (1UL << 31));
    sample = original + ((folded - original) * wf_balance >> 15);
  } else {
    int32_t wf_balance = -parameter_;
    int32_t original = sine;
    phase += 1UL << 30;
    int32_t tri = phase < (1UL << 31) ? phase << 1 : ~(phase << 1);
    int32_t folded = Interpolate1022(wav_fold_power, tri);
    sample = original + ((folded - original) * wf_balance >> 15);
  }
  return sample;
}

int16_t Lfo::ComputeSampleTriangle() {
  if (parameter_ != previous_parameter_) {
    uint16_t slope_offset = parameter_ + 32768;
    if (slope_offset <= 1) {
      decay_factor_ = 32768 << kSlopeBits;
      attack_factor_ = 1 << (kSlopeBits - 1);
    } else {
      decay_factor_ = (32768 << kSlopeBits) / slope_offset;
      attack_factor_ = (32768 << kSlopeBits) / (65536 - slope_offset);
    }
    end_of_attack_ = (static_cast<uint32_t>(slope_offset) << 16);
    previous_parameter_ = parameter_;
  }

  uint32_t phase = phase_;
  uint32_t skewed_phase = phase;
  if (phase < end_of_attack_) {
    skewed_phase = (phase >> kSlopeBits) * decay_factor_;
  } else {
    skewed_phase = ((phase - end_of_attack_) >> kSlopeBits) * attack_factor_;
    skewed_phase += 1L << 31;
  }
  return skewed_phase < 1UL << 31
      ? -32768 + (skewed_phase >> 15)
      :  32767 - (skewed_phase >> 15);
}

int16_t Lfo::ComputeSampleSquare() {
  uint32_t threshold = static_cast<uint32_t>(parameter_ + 32768) << 16;
  if (threshold < (phase_increment_ << 1)) {
    threshold = phase_increment_ << 1;
  } else if (~threshold < (phase_increment_ << 1)) {
    threshold = ~(phase_increment_ << 1);
  }
  return phase_ < threshold ? 32767 : -32767;
}

int16_t Lfo::ComputeSampleSteps() {
  uint16_t quantization_levels = 2 + (((parameter_ + 32768) * 15) >> 16);
  uint16_t scale = 65535 / (quantization_levels - 1);
  uint32_t phase = phase_;
  uint32_t tri_phase = phase;
  uint32_t tri = tri_phase < (1UL << 31) ? tri_phase << 1 : ~(tri_phase << 1);
  return ((tri >> 16) * quantization_levels >> 16) * scale - 32768;
}

int16_t Lfo::ComputeSampleNoise() {
  uint32_t phase = phase_;
  if (phase < phase_increment_) {
    value_ = next_value_;
    next_value_ = Random::GetSample();
  }
  int16_t sample;
  int32_t linear_interpolation = value_ + \
      ((next_value_ - value_) * static_cast<int32_t>(phase >> 17) >> 15);
  if (parameter_ < 0) {
    int32_t balance = parameter_ + 32767;
    sample = value_ + ((linear_interpolation - value_) * balance >> 15);
  } else {
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = value_ + \
        ((next_value_ - value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
        ((smooth_interpolation - linear_interpolation) * parameter_ >> 15);
  }
  return sample;
}

/* static */
Lfo::ComputeSampleFn Lfo::compute_sample_fn_table_[] = {
  &Lfo::ComputeSampleSine,
  &Lfo::ComputeSampleTriangle,
  &Lfo::ComputeSampleSquare,
  &Lfo::ComputeSampleSteps,
  &Lfo::ComputeSampleNoise
};

// Repeat for internally frequency-modulated LFO

void FmLfo::Init() {
  rate_ = 0;
  shape_ = LFO_SHAPE_SQUARE;
  parameter_ = 0;
  reset_phase_ = 0;
  previous_parameter_ = 32767;
  level_ = 32767;
  fm_rate_ = 0;
  fm_parameter_ = 0;
  fm_reset_phase_ = 0;
  fm_delta_ = 0 ;

}

void FmLfo::set_shape_parameter_preset(uint16_t value) {
  value = (value >> 8) * 7 >> 8;
  set_shape(static_cast<LfoShape>(presets[value][0]));
  set_parameter(presets[value][1]);
}

void FmLfo::Process(const GateFlags* gate_flags, int16_t* out, size_t size) {
  while (size--) {
    // internal FM oscillator first
    int32_t fm_a = lut_lfo_increments[fm_rate_ >> 8];
    int32_t fm_b = lut_lfo_increments[(fm_rate_ >> 8) + 1];
    fm_phase_increment_ = fm_a + (((fm_b - fm_a) >> 1) * (fm_rate_ & 0xff) >> 7);

    GateFlags gate_flag = *gate_flags++;
    if (gate_flag & GATE_FLAG_RISING) {
      bool fm_reset_phase = true;
      if (fm_reset_phase) {
        fm_phase_ = fm_reset_phase_;
      }
    }

    fm_phase_ += fm_phase_increment_;
    int32_t fm_sample = FmLfo::ComputeModulation();
    fm_delta_ = (fm_sample * fm_depth_) >> 18;
    // now actual LFO
    uint32_t unclipped_modulated_rate = rate_ + fm_delta_;
    if (unclipped_modulated_rate > 65535) {
      unclipped_modulated_rate = 65335 ;
    } else if (unclipped_modulated_rate <0) {
      unclipped_modulated_rate = 0 ;
    }
    uint16_t modulated_rate = static_cast<uint16_t>(unclipped_modulated_rate) ;
    int32_t a = lut_lfo_increments[modulated_rate >> 8];
    int32_t b = lut_lfo_increments[(modulated_rate >> 8) + 1];
    phase_increment_ = a + (((b - a) >> 1) * (modulated_rate & 0xff) >> 7);

    if (gate_flag & GATE_FLAG_RISING) {
      bool reset_phase = true;
      if (reset_phase) {
        phase_ = reset_phase_;
      }
    }
    phase_ += phase_increment_;
    int32_t sample = (this->*compute_sample_fn_table_[shape_])();
    *out++ = sample * level_ >> 15;
  }
}

int16_t FmLfo::ComputeSampleSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  if (parameter_ > 0) {
    int32_t wf_balance = parameter_;
    int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
    int32_t original = sine;
    int32_t folded = Interpolate1022(
        wav_fold_sine, original * wf_gain + (1UL << 31));
    sample = original + ((folded - original) * wf_balance >> 15);
  } else {
    int32_t wf_balance = -parameter_;
    int32_t original = sine;
    phase += 1UL << 30;
    int32_t tri = phase < (1UL << 31) ? phase << 1 : ~(phase << 1);
    int32_t folded = Interpolate1022(wav_fold_power, tri);
    sample = original + ((folded - original) * wf_balance >> 15);
  }
  return sample;
}

int16_t FmLfo::ComputeModulation() {
  uint32_t phase = fm_phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  if (!random_mod_) {
    int32_t wf_balance = fm_parameter_;
    int32_t wf_gain = 2048 + \
          (static_cast<int32_t>(fm_parameter_) * (65535 - 2048) >> 15);
    int32_t original = sine;
    int32_t folded = Interpolate1022(
          wav_fold_sine, original * wf_gain + (1UL << 31));
    sample = original + ((folded - original) * wf_balance >> 15);
  } else {
    if (phase < fm_phase_increment_) {
      fm_value_ = fm_next_value_;
      fm_next_value_ = Random::GetSample();
    }
    int32_t linear_interpolation = fm_value_ + \
        ((fm_next_value_ - fm_value_) * static_cast<int32_t>(phase >> 17) >> 15);
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = fm_value_ + \
          ((next_value_ - fm_value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
          ((smooth_interpolation - linear_interpolation) * fm_parameter_ >> 15);
  }
  return sample;
}

int16_t FmLfo::ComputeSampleTriangle() {
  if (parameter_ != previous_parameter_) {
    uint16_t slope_offset = parameter_ + 32768;
    if (slope_offset <= 1) {
      decay_factor_ = 32768 << kSlopeBits;
      attack_factor_ = 1 << (kSlopeBits - 1);
    } else {
      decay_factor_ = (32768 << kSlopeBits) / slope_offset;
      attack_factor_ = (32768 << kSlopeBits) / (65536 - slope_offset);
    }
    end_of_attack_ = (static_cast<uint32_t>(slope_offset) << 16);
    previous_parameter_ = parameter_;
  }

  uint32_t phase = phase_;
  uint32_t skewed_phase = phase;
  if (phase < end_of_attack_) {
    skewed_phase = (phase >> kSlopeBits) * decay_factor_;
  } else {
    skewed_phase = ((phase - end_of_attack_) >> kSlopeBits) * attack_factor_;
    skewed_phase += 1L << 31;
  }
  return skewed_phase < 1UL << 31
      ? -32768 + (skewed_phase >> 15)
      :  32767 - (skewed_phase >> 15);
}

int16_t FmLfo::ComputeSampleSquare() {
  uint32_t threshold = static_cast<uint32_t>(parameter_ + 32768) << 16;
  if (threshold < (phase_increment_ << 1)) {
    threshold = phase_increment_ << 1;
  } else if (~threshold < (phase_increment_ << 1)) {
    threshold = ~(phase_increment_ << 1);
  }
  return phase_ < threshold ? 32767 : -32767;
}

int16_t FmLfo::ComputeSampleSteps() {
  uint16_t quantization_levels = 2 + (((parameter_ + 32768) * 15) >> 16);
  uint16_t scale = 65535 / (quantization_levels - 1);
  uint32_t phase = phase_;
  uint32_t tri_phase = phase;
  uint32_t tri = tri_phase < (1UL << 31) ? tri_phase << 1 : ~(tri_phase << 1);
  return ((tri >> 16) * quantization_levels >> 16) * scale - 32768;
}

int16_t FmLfo::ComputeSampleNoise() {
  uint32_t phase = phase_;
  if (phase < phase_increment_) {
    value_ = next_value_;
    next_value_ = Random::GetSample();
  }
  int16_t sample;
  int32_t linear_interpolation = value_ + \
      ((next_value_ - value_) * static_cast<int32_t>(phase >> 17) >> 15);
  if (parameter_ <= 0) {
    int32_t balance = parameter_ + 32767;
    sample = value_ + ((linear_interpolation - value_) * balance >> 15);
  } else {
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = value_ + \
        ((next_value_ - value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
        ((smooth_interpolation - linear_interpolation) * parameter_ >> 15);
  }
  return sample;
}

/* static */
FmLfo::ComputeSampleFn FmLfo::compute_sample_fn_table_[] = {
  &FmLfo::ComputeSampleSine,
  &FmLfo::ComputeSampleTriangle,
  &FmLfo::ComputeSampleSquare,
  &FmLfo::ComputeSampleSteps,
  &FmLfo::ComputeSampleNoise
};

////////////////////////////////////////////////
// Repeat for internally waveshape-modulated LFO

void WsmLfo::Init() {
  rate_ = 0;
  shape_ = WSMLFO_SHAPE_SQUARE;
  parameter_ = 0;
  reset_phase_ = 0;
  previous_parameter_ = 32767;
  level_ = 32767;
  wsm_rate_ = 0;
  wsm_parameter_ = 0;
  wsm_reset_phase_ = 0;
  wsm_delta_ = 0 ;
}

const int16_t wsmlfo_presets[7][2] = {
  { WSMLFO_SHAPE_FOLDED_SINE, 0 },
  { WSMLFO_SHAPE_FOLDED_POWER_SINE, 0 },
  { WSMLFO_SHAPE_OVERDRIVEN_SINE, 0 },
  { WSMLFO_SHAPE_TRIANGLE, 0 },
  { WSMLFO_SHAPE_TRIANGLE, 32767 },
  { WSMLFO_SHAPE_SQUARE, 0 },
  { WSMLFO_SHAPE_NOISE, -32767 },
  // { WSMLFO_SHAPE_NOISE, 32767 },
} ;

void WsmLfo::set_shape_parameter_preset(uint16_t value) {
  value = (value >> 8) * 7 >> 8;
  set_shape(static_cast<WsmLfoShape>(presets[value][0]));
  set_parameter(presets[value][1]);
}

void WsmLfo::Process(const GateFlags* gate_flags, int16_t* out, size_t size) {
  while (size--) {
    // internal waveshape modulation oscillator first
    int32_t wsm_a = lut_lfo_increments[wsm_rate_ >> 8];
    int32_t wsm_b = lut_lfo_increments[(wsm_rate_ >> 8) + 1];
    wsm_phase_increment_ = wsm_a + (((wsm_b - wsm_a) >> 1) * (wsm_rate_ & 0xff) >> 7);
    GateFlags gate_flag = *gate_flags++;
    if (gate_flag & GATE_FLAG_RISING) {
      bool wsm_reset_phase = true;
      if (wsm_reset_phase) {
        wsm_phase_ = wsm_reset_phase_;
      }
    }
    wsm_phase_ += wsm_phase_increment_;
    int32_t wsm_sample = WsmLfo::ComputeModulation();
    wsm_delta_ = (wsm_sample * wsm_depth_) >> 16;
    parameter_ = wsm_delta_ ;
    // now actual LFO
    int32_t a = lut_lfo_increments[rate_ >> 8];
    int32_t b = lut_lfo_increments[(rate_ >> 8) + 1];
    phase_increment_ = a + (((b - a) >> 1) * (rate_ & 0xff) >> 7);
    if (gate_flag & GATE_FLAG_RISING) {
      bool reset_phase = true;
      if (reset_phase) {
        phase_ = reset_phase_;
      }
    }
    phase_ += phase_increment_;
    int32_t sample = (this->*compute_sample_fn_table_[shape_])();
    *out++ = sample;
  }
}

int16_t WsmLfo::ComputeSampleFoldedSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
  int32_t original = sine;
  int32_t folded = Interpolate1022(
        wav_fold_sine, original * wf_gain + (1UL << 31));
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample;
}

int16_t WsmLfo::ComputeSampleFoldedPowerSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t original = sine;
  phase += 1UL << 30;
  int32_t tri = phase < (1UL << 31) ? phase << 1 : ~(phase << 1);
  int32_t folded = Interpolate1022(wav_fold_power, tri);
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample ;
}

int16_t WsmLfo::ComputeSampleOverdrivenSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
  int32_t original = sine;
  int32_t folded = Interpolate1022(
        wav_overdrive, original * wf_gain + (1UL << 31));
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample;
}

int16_t WsmLfo::ComputeModulation() {
  uint32_t phase = wsm_phase_;
  int16_t sample;
  if (!random_mod_) {
    int16_t sine = Interpolate1022(wav_sine, phase);
    int32_t wf_balance = wsm_parameter_;
    int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(wsm_parameter_) * (65535 - 2048) >> 15);
    int32_t original = sine;
    int32_t folded = Interpolate1022(
        wav_fold_sine, original * wf_gain + (1UL << 31));
    sample = original + ((folded - original) * wf_balance >> 15);
  } else {
    if (phase < wsm_phase_increment_) {
      wsm_value_ = wsm_next_value_;
      wsm_next_value_ = Random::GetSample();
    }
    int32_t linear_interpolation = wsm_value_ + \
        ((wsm_next_value_ - wsm_value_) * static_cast<int32_t>(phase >> 17) >> 15);
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = wsm_value_ + \
          ((wsm_next_value_ - wsm_value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
          ((smooth_interpolation - linear_interpolation) * wsm_parameter_ >> 15);
  }
  return sample;
}

int16_t WsmLfo::ComputeSampleTriangle() {
  if (parameter_ != previous_parameter_) {
    uint16_t slope_offset = parameter_ + 32768;
    if (slope_offset <= 1) {
      decay_factor_ = 32768 << kSlopeBits;
      attack_factor_ = 1 << (kSlopeBits - 1);
    } else {
      decay_factor_ = (32768 << kSlopeBits) / slope_offset;
      attack_factor_ = (32768 << kSlopeBits) / (65536 - slope_offset);
    }
    end_of_attack_ = (static_cast<uint32_t>(slope_offset) << 16);
    previous_parameter_ = parameter_;
  }

  uint32_t phase = phase_;
  uint32_t skewed_phase = phase;
  if (phase < end_of_attack_) {
    skewed_phase = (phase >> kSlopeBits) * decay_factor_;
  } else {
    skewed_phase = ((phase - end_of_attack_) >> kSlopeBits) * attack_factor_;
    skewed_phase += 1L << 31;
  }
  return skewed_phase < 1UL << 31
      ? -32768 + (skewed_phase >> 15)
      :  32767 - (skewed_phase >> 15);
}

int16_t WsmLfo::ComputeSampleSquare() {
  uint32_t threshold = static_cast<uint32_t>(parameter_ + 32768) << 16;
  if (threshold < (phase_increment_ << 1)) {
    threshold = phase_increment_ << 1;
  } else if (~threshold < (phase_increment_ << 1)) {
    threshold = ~(phase_increment_ << 1);
  }
  return phase_ < threshold ? 32767 : -32767;
}

int16_t WsmLfo::ComputeSampleNoise() {
  uint32_t phase = phase_;
  if (phase < phase_increment_) {
    value_ = next_value_;
    next_value_ = Random::GetSample();
  }
  int16_t sample;
  int32_t linear_interpolation = value_ + \
      ((next_value_ - value_) * static_cast<int32_t>(phase >> 17) >> 15);
  if (parameter_ <= 0) {
    int32_t balance = parameter_ + 32767;
    sample = value_ + ((linear_interpolation - value_) * balance >> 15);
  } else {
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = value_ + \
        ((next_value_ - value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
        ((smooth_interpolation - linear_interpolation) * parameter_ >> 15);
  }
  return sample;
}

/* static */
WsmLfo::ComputeSampleFn WsmLfo::compute_sample_fn_table_[] = {
  &WsmLfo::ComputeSampleFoldedSine,
  &WsmLfo::ComputeSampleFoldedPowerSine,
  &WsmLfo::ComputeSampleOverdrivenSine,
  &WsmLfo::ComputeSampleTriangle,
  &WsmLfo::ComputeSampleSquare,
  &WsmLfo::ComputeSampleNoise
};

///////////////////////////////////////////
// Repeat for audio-frequency PLL oscillator

void Plo::Init() {
  rate_ = 0;
  shape_ = WSMLFO_SHAPE_SQUARE;
  parameter_ = 0;
  // reset_phase_ = 0;
  sync_ = true;
  previous_parameter_ = 32767;
  level_ = 32767;
  wsm_rate_ = 0;
  wsm_parameter_ = 0;
  // wsm_reset_phase_ = 0;
  // wsm_delta_ = 0 ;

  sync_counter_ = kSyncCounterMaxTime;
  pattern_predictor_.Init();

  pitch_multiplier_ = 0;
}

void Plo::set_shape_parameter_preset(uint16_t value) {
  value = (value >> 8) * 7 >> 8;
  set_shape(static_cast<WsmLfoShape>(presets[value][0]));
  set_parameter(presets[value][1]);
}

void Plo::set_pitch_coefficient(uint16_t value) {
  pitch_multiplier_ = static_cast<int8_t>(static_cast<int16_t>(-32767 + value) >> 13);
}

void Plo::Process(const GateFlags* gate_flags, int16_t* out, size_t size) {
  while (size--) {
    GateFlags gate_flag = *gate_flags++;

    // internal waveshape modulation oscillator first
    if (wsm_depth_) {
      int32_t wsm_a = lut_lfo_increments[wsm_rate_ >> 8];
      int32_t wsm_b = lut_lfo_increments[(wsm_rate_ >> 8) + 1];
      wsm_phase_increment_ = wsm_a + (((wsm_b - wsm_a) >> 1) * (wsm_rate_ & 0xff) >> 7);
      wsm_phase_ += wsm_phase_increment_;
      int32_t wsm_sample = Plo::ComputeModulationSine();
      parameter_ = (wsm_sample * wsm_depth_) >> 16;
    }

    ++sync_counter_;
    if (gate_flag & GATE_FLAG_RISING) {
        if (sync_counter_ < kSyncCounterMaxTime) {
          uint32_t period = 0;
          if (sync_counter_ < 1920) {
            period = (3 * period_ + sync_counter_) >> 2;
          } else {
            period = pattern_predictor_.Predict(sync_counter_);
          }
          if (period != period_) {
            period_ = period;
            phase_increment_ = 0xffffffff / period;
            phase_increment_ = pitch_multiplier_ < 0 ?
                                phase_increment_ >> -pitch_multiplier_ :
                                phase_increment_ << pitch_multiplier_ ;
          }
        }
        sync_counter_ = 0;
    }
    phase_ += phase_increment_;
    // int32_t sample = (this->*compute_sample_fn_table_[shape_])();
    // output_buffer->Overwrite(sample);
    *out++ = (this->*compute_sample_fn_table_[shape_])();
  }
}

int16_t Plo::ComputeSampleFoldedSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
  int32_t original = sine;
  int32_t folded = Interpolate1022(
        wav_fold_sine, original * wf_gain + (1UL << 31));
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample;
}

int16_t Plo::ComputeSampleFoldedPowerSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t original = sine;
  phase += 1UL << 30;
  int32_t tri = phase < (1UL << 31) ? phase << 1 : ~(phase << 1);
  int32_t folded = Interpolate1022(wav_fold_power, tri);
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample ;
}

int16_t Plo::ComputeSampleOverdrivenSine() {
  uint32_t phase = phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  int16_t sample;
  int32_t wf_balance = (parameter_ + 32767) >> 1;
  int32_t wf_gain = 2048 + \
        (static_cast<int32_t>(parameter_) * (65535 - 2048) >> 15);
  int32_t original = sine;
  int32_t folded = Interpolate1022(
        wav_overdrive, original * wf_gain + (1UL << 31));
  sample = original + ((folded - original) * wf_balance >> 15);
  return sample;
}

int16_t Plo::ComputeModulationSine() {
  uint32_t phase = wsm_phase_;
  int16_t sine = Interpolate1022(wav_sine, phase);
  return sine ;
}

int16_t Plo::ComputeSampleTriangle() {
  if (parameter_ != previous_parameter_) {
    uint16_t slope_offset = parameter_ + 32768;
    if (slope_offset <= 1) {
      decay_factor_ = 32768 << kSlopeBits;
      attack_factor_ = 1 << (kSlopeBits - 1);
    } else {
      decay_factor_ = (32768 << kSlopeBits) / slope_offset;
      attack_factor_ = (32768 << kSlopeBits) / (65536 - slope_offset);
    }
    end_of_attack_ = (static_cast<uint32_t>(slope_offset) << 16);
    previous_parameter_ = parameter_;
  }

  uint32_t phase = phase_;
  uint32_t skewed_phase = phase;
  if (phase < end_of_attack_) {
    skewed_phase = (phase >> kSlopeBits) * decay_factor_;
  } else {
    skewed_phase = ((phase - end_of_attack_) >> kSlopeBits) * attack_factor_;
    skewed_phase += 1L << 31;
  }
  return skewed_phase < 1UL << 31
      ? -32768 + (skewed_phase >> 15)
      :  32767 - (skewed_phase >> 15);
}

int16_t Plo::ComputeSampleSquare() {
  uint32_t threshold = static_cast<uint32_t>(parameter_ + 32768) << 16;
  if (threshold < (phase_increment_ << 1)) {
    threshold = phase_increment_ << 1;
  } else if (~threshold < (phase_increment_ << 1)) {
    threshold = ~(phase_increment_ << 1);
  }
  return phase_ < threshold ? 32767 : -32767;
}

int16_t Plo::ComputeSampleNoise() {
  uint32_t phase = phase_;
  if (phase < phase_increment_) {
    value_ = next_value_;
    next_value_ = Random::GetSample();
  }
  int16_t sample;
  int32_t linear_interpolation = value_ + \
      ((next_value_ - value_) * static_cast<int32_t>(phase >> 17) >> 15);
  if (parameter_ < 0) {
    int32_t balance = parameter_ + 32767;
    sample = value_ + ((linear_interpolation - value_) * balance >> 15);
  } else {
    int16_t raised_cosine = Interpolate824(lut_raised_cosine, phase) >> 1;
    int32_t smooth_interpolation = value_ + \
        ((next_value_ - value_) * raised_cosine >> 15);
    sample = linear_interpolation + \
        ((smooth_interpolation - linear_interpolation) * parameter_ >> 15);
  }
  return sample;
}

/* static */
Plo::ComputeSampleFn Plo::compute_sample_fn_table_[] = {
  &Plo::ComputeSampleFoldedSine,
  &Plo::ComputeSampleFoldedPowerSine,
  &Plo::ComputeSampleOverdrivenSine,
  &Plo::ComputeSampleTriangle,
  &Plo::ComputeSampleSquare,
  &Plo::ComputeSampleNoise
};

/*
 * Chaotic attractors (Lorenz, Rossler, Halvorsen, Thomas)
 *
 * Integrated with Heun's method, at most one step every 4 samples, with
 * linear interpolation of the output in between. The state is stored as
 * signed 8.24 fixed point, derivatives as 12.20, with 32 x 32 -> 64-bit
 * products. Knob 4 parameters and output scaling are computed in
 * ApplyShape() and UpdateOutputScaling(), at control rate.
 */

#define FIX24(x) static_cast<int64_t>((x) * (1 << 24))

// Lorenz: dx/dt = s (y - x), dy/dt = x (rho - z) - y, dz/dt = xy - bz
// The state is stored at 1/16 scale (X = x / 16...):
// dX/dt = s (Y - X), dY/dt = X (rho - 16Z) - Y, dZ/dt = 16XY - bZ.
// At large rho, the transient after a reset or a quick turn of knob 4 takes
// z to ~480 and dy/dt to ~19000, i.e. 30 and 1200 at 1/16 scale, within the
// 8.24 state and 12.20 derivative ranges.
// rho goes from 250 down to 28 along an exponential curve. In the true system:
// 28-60: classic two-lobe chaos, with stays of up to ~15 loops in a lobe;
// 60-95: chaos switching lobes after 1-4 loops; periodic windows at ~100
// and ~126.5; 147-166: periodic, 2 loops in each lobe; 180-215: chaos,
// nearly always alternating lobes; from ~230: a simple symmetric cycle.
const int32_t kLorenzSigma = 10;  // integer
const int32_t kLorenzBeta = FIX24(8.0 / 3.0);
// The loop frequency grows as ~sqrt(rho): time is scaled by
// sqrt(kLorenzRhoReference / rho) to keep it roughly independent of rho.
const int32_t kLorenzRhoReference = 28;

// rho / 16 (8.24), and output scaling (gains for the 1/16-scale state, z
// center at 1/16 scale), at 17 knob 4 positions: rho = 250 (28 / 250)^knob.
// Fitted to accurate (RK4) simulations: the output range is the envelope
// over the neighbouring positions, with an 8% margin, so that interpolated
// settings and the edges of periodic windows do not clip.
struct LorenzShape {
  int32_t rho;
  int32_t x_gain;
  int32_t z_center;
  int32_t z_gain;
};

const LorenzShape kLorenzShape[17] = {
  {FIX24(15.6250),  9348, FIX24(14.5832),  4753},  // rho = 250.0
  {FIX24(13.6269),  7537, FIX24(12.1110),  3356},  // rho = 218.0
  {FIX24(11.8843),  7537, FIX24(11.8054),  3415},  // rho = 190.2
  {FIX24(10.3645),  7954, FIX24(11.3160),  3630},  // rho = 165.8
  {FIX24(9.0391),  9342, FIX24(8.5417),  4856},  // rho = 144.6
  {FIX24(7.8832),  9342, FIX24(8.2353),  4613},  // rho = 126.1
  {FIX24(6.8751),  9917, FIX24(7.0945),  5026},  // rho = 110.0
  {FIX24(5.9959), 10549, FIX24(6.1469),  5572},  // rho = 95.9
  {FIX24(5.2291), 11344, FIX24(5.4440),  6248},  // rho = 83.7
  {FIX24(4.5604), 11833, FIX24(4.8502),  7008},  // rho = 73.0
  {FIX24(3.9772), 13397, FIX24(4.0552),  8168},  // rho = 63.6
  {FIX24(3.4686), 14214, FIX24(3.5935),  9052},  // rho = 55.5
  {FIX24(3.0251), 15428, FIX24(3.0523), 10448},  // rho = 48.4
  {FIX24(2.6382), 16614, FIX24(2.7424), 11750},  // rho = 42.2
  {FIX24(2.3008), 18159, FIX24(2.3466), 13314},  // rho = 36.8
  {FIX24(2.0066), 20275, FIX24(1.9894), 15779},  // rho = 32.1
  {FIX24(1.7500), 22045, FIX24(1.7549), 18159},  // rho = 28.0
};

// Rossler: dx/dt = -(y + z), dy/dt = x + ay, dz/dt = b + z (x - c)
// c goes from 2.5 (period 1), through period doubling (~2.8, ~3.9), to
// chaos (above ~4.2, with periodic windows), up to 7.5. Knob 4 ends in chaos
// like for the other attractors: c = 8 is a 5-peak window.
const int32_t kRosslerA = FIX24(0.2);
const int32_t kRosslerB = FIX24(0.2) >> 4;  // 12.20 (added to a derivative)
const int64_t kRosslerCMin = FIX24(2.5);
const int64_t kRosslerCRange = FIX24(5.0);

// Halvorsen: dx/dt = -ax - 4y - 4z - y^2 (and cyclic permutations)
// a goes from kHalvorsenAMax to kHalvorsenAMax - kHalvorsenARange. In the
// true system: a >= 2.6: 2-peak cycle; 1.85-2.55: 3- to 5-peak patterns;
// 1.6-1.8: 6- to 7-peak patterns; 1.25-1.55: chaotic (with narrow periodic
// windows at 1.5, 1.375 and 1.32). The size changes little. Below ~1.2, it
// diverges.
const int64_t kHalvorsenAMax = FIX24(2.2);
const int64_t kHalvorsenARange = FIX24(0.9);

// Thomas: dx/dt = sin(y) - bx, dy/dt = sin(z) - by, dz/dt = sin(x) - bz
// b goes from kThomasBMax to kThomasBMax - kThomasBRange. In the true system:
// 0.16-0.175: 3-peak pattern; 0.11-0.155: chaotic bands and periodic
// windows; b <= 0.10: chaotic random walk across the lattice, with a range
// growing as ~0.7/b. 0.18-0.19 is chaotic, excluded so that knob 4 goes
// from order to chaos like for the other attractors. Above ~0.20, the orbit
// is a limit cycle confined to one lattice cell: a small wave offset from
// zero, nearly the same across b > 0.22.
// The state is bounded by 1/b, so it cannot diverge.
const int64_t kThomasBMax = FIX24(0.175);
const int64_t kThomasBRange = FIX24(0.125);
// Converts an 8.24 angle in radians to a 32-bit phase: 2^32 / (2 pi) / 2^24,
// scaled by 2^16.
const int64_t kThomasRadiansToPhase = 2670177;

// At slow rates, dt per sample is so small (down to ~2^-21) that the
// increments would round to zero and the state would freeze. Integration
// time is thus accumulated until it reaches this minimum step (2^-13).
const int32_t kAttractorMinStep = 1 << 11;

// Attractor time per cycle of the standard LFO's frequency, in 16.16 units
// of 1/256: the rate knob follows the standard LFO (0.03 to 160 Hz), with
// the attractor's average peak rate on output 1 matching the LFO frequency.
// Calibrated in simulation.
const uint32_t kAttractorTimePerCycle[ATTRACTOR_LAST] = {
  244,   // Lorenz: median across knob 4. 0.7x at rho > 200, where x
         // alternates lobes on every loop (one maximum per 2 loops).
  1480,  // Rossler
  262,   // Halvorsen: median across knob 4 (0.6x-1.1x, slowest at a > 2)
  2790,  // Thomas: median across knob 4. Between 0.75x and 1.3x at any one
         // setting: the number of peaks per loop changes with the regime.
};

// Samples per integration step, as a power of two: a Heun step is too
// costly for every sample. With one step every 4 samples, each attractor
// costs ~230-270 cycles per sample at full rate on the STM32F103, leaving
// room for knob changes and a heavy function (e.g. the randomised snare
// drum) on the other channel. Stepping Rossler every 2 samples doubled its
// top speed, but overloaded the CPU in those cases.
const uint8_t kAttractorStepShift = 2;

// Minimum number of blocks between two knob 4 updates (see set_shape()):
// still 1500 updates per second.
const uint8_t kShapeUpdatePeriod = 8;

// Largest accurate Heun step for each system. At dt 0.04, Halvorsen diverges
// and Rossler lands in the wrong regime (e.g. chaotic instead of period 5 at
// c = 4.7); Lorenz and Thomas stay accurate up to 0.045 and 0.18. Only
// Rossler reaches its limit, in the top ~16% of the rate knob, where it
// levels off at ~41 Hz. At full rate, the others take steps of ~0.013
// (Lorenz, Halvorsen) and 0.145 (Thomas).
const int32_t kAttractorMaxStep[ATTRACTOR_LAST] = {
  FIX24(0.045),
  FIX24(0.02),
  FIX24(0.02),
  FIX24(0.18),
};

// Any state variable beyond this magnitude means the integration has
// diverged (8.24 fixed point saturates at +/-128). The largest are Lorenz
// z / 16 (~30 in transients at rho = 250) and Thomas's random walk (~20 at
// b = 0.05).
const int64_t kAttractorLimit = FIX24(120.0);

// Output levels are set so that the attractor spans about +/-kOutputSpan.
const int64_t kOutputSpan = 30500;

// Arithmetic below uses 32-bit operands with 64-bit products (a single
// SMULL on Cortex-M3), instead of full 64 x 64-bit multiplies, which cost
// about twice as much. State is 8.24; derivatives are 12.20 (+/-2048: the
// largest seen are ~1200, Lorenz dY in transients at rho = 250, and Rossler
// dz at the top of knob 4).

// a * b with a, b in 8.24, result in 12.20.
static inline int32_t Mul28(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<int64_t>(a) * b >> 28);
}

// Increment (8.24) for a step of dt (8.24) along derivative d (12.20), with
// rounding: a plain arithmetic shift rounds towards -infinity, which biases
// the small increments seen at slow rates.
static inline int32_t Increment(int32_t dt, int32_t d) {
  return static_cast<int32_t>(
      (static_cast<int64_t>(dt) * d + (1 << 19)) >> 20);
}

static inline bool WithinLimits(int64_t x, int64_t y, int64_t z) {
  return x <= kAttractorLimit && x >= -kAttractorLimit &&
      y <= kAttractorLimit && y >= -kAttractorLimit &&
      z <= kAttractorLimit && z >= -kAttractorLimit;
}

// sin() of an 8.24 angle in radians, returned as 12.20. The 32-bit phase
// wraps around, which takes care of the periodicity.
static inline int32_t Sine1220(int32_t angle) {
  uint32_t phase = static_cast<uint32_t>(
      static_cast<int64_t>(angle) * kThomasRadiansToPhase >> 16);
  return static_cast<int32_t>(Interpolate1022(wav_sine, phase)) << 5;
}

// kOutputSpan / (a * p + b), with p, a, b in 8.24 units: the gain for an
// attractor whose half-range is a * p + b. 32-bit division only (computed in
// 8.8): 64-bit division would pull __aeabi_ldivmod and its unwind tables
// from libgcc, which the linker script does not accommodate.
static inline int32_t SpanGain(int64_t p, int64_t a, int64_t b) {
  int32_t half_range = static_cast<int32_t>(((a * p >> 24) + b) >> 16);
  return static_cast<int32_t>(kOutputSpan << 8) / half_range;
}

void Lorenz::Init() {
  rate_ = 0;
  level_ = 32767;
  // voice_ is not reset here: it is set once per channel by
  // Processors::Init, while Init() is called on every function change.
  attractor_ = ATTRACTOR_LORENZ;
  target_shape_ = 65535;
  shape_update_countdown_ = 0;
  // Also updates the output scaling for the new attractor_.
  ApplyShape(target_shape_);
  Reset();
}

void Lorenz::Reset() {
  if (attractor_ == ATTRACTOR_HALVORSEN) {
    x_ = FIX24(1.0);
  } else {
    x_ = FIX24(0.1);
  }
  y_ = 0;
  z_ = 0;
  // Also restart the step timing and output interpolation, so that the
  // output after a gate reset is exactly the same every time.
  dt_accumulator_ = 0;
  step_counter_ = 0;
  sample_ = ComputeSample();
  ramp_start_ = sample_;
  ramp_position_ = 1 << kAttractorStepShift;  // Ramp complete.
}

int16_t Lorenz::ComputeSample() const {
  int64_t scaled;
  if (attractor_ == ATTRACTOR_HALVORSEN) {
    scaled = static_cast<int64_t>(projection_[0]) * x_ + \
        static_cast<int64_t>(projection_[1]) * y_ + \
        static_cast<int64_t>(projection_[2]) * z_;
  } else {
    int32_t value = x_;
    if (voice_) {
      value = attractor_ == ATTRACTOR_LORENZ ? z_ : y_;
    }
    // (value - center) can exceed 32 bits only for a state beyond the
    // runaway limit; >> 8 makes it fit, for a 32 x 32-bit product.
    int32_t offset = static_cast<int32_t>(
        (static_cast<int64_t>(value) - output_center_) >> 8);
    scaled = static_cast<int64_t>(offset) * output_gain_ << 8;
  }
  int32_t sample = static_cast<int32_t>(scaled >> 24);
  CONSTRAIN(sample, -32767, 32767);
  return sample * level_ >> 15;
}

// floor(sqrt(x)), bit by bit.
static uint32_t SquareRoot(uint32_t x) {
  uint32_t root = 0;
  uint32_t bit = 1UL << 30;
  while (bit > x) {
    bit >>= 2;
  }
  while (bit) {
    if (x >= root + bit) {
      x -= root + bit;
      root = (root >> 1) + bit;
    } else {
      root >>= 1;
    }
    bit >>= 2;
  }
  return root;
}

void Lorenz::ApplyShape(uint16_t value) {
  // Only the current attractor's parameters: set_attractor() calls this
  // again on a change.
  shape_ = value;
  switch (attractor_) {
    case ATTRACTOR_LORENZ:
      {
        const LorenzShape& a = kLorenzShape[value >> 12];
        const LorenzShape& b = kLorenzShape[(value >> 12) + 1];
        lorenz_rho_ = a.rho + static_cast<int32_t>(
            static_cast<int64_t>(b.rho - a.rho) * (value & 0xfff) >> 12);
        // sqrt(28 / rho) in 16.16: 28 / rho in 2.30 (from 8.8 values, 32-bit
        // division only), whose square root is in 1.15. lorenz_rho_ is
        // rho / 16 in 8.24, i.e. rho in 8.8 after >> 12.
        uint32_t ratio = (static_cast<uint32_t>(kLorenzRhoReference << 8)
            << 18) / static_cast<uint32_t>(lorenz_rho_ >> 12) << 12;
        lorenz_dt_scale_ = static_cast<int32_t>(SquareRoot(ratio) << 1);
      }
      break;
    case ATTRACTOR_ROSSLER:
      rossler_c_ = kRosslerCMin + (kRosslerCRange * value >> 16);
      break;
    case ATTRACTOR_HALVORSEN:
      halvorsen_a_ = kHalvorsenAMax - (kHalvorsenARange * value >> 16);
      break;
    default:
      thomas_b_ = kThomasBMax - (kThomasBRange * value >> 16);
      break;
  }
  UpdateOutputScaling();
}

void Lorenz::UpdateOutputScaling() {
  // Centers and half-ranges as functions of the knob 4 parameter, fitted to
  // accurate (RK4) simulations of each system.
  switch (attractor_) {
    case ATTRACTOR_LORENZ:
      {
        // Interpolated from kLorenzShape.
        const LorenzShape& a = kLorenzShape[shape_ >> 12];
        const LorenzShape& b = kLorenzShape[(shape_ >> 12) + 1];
        int32_t fraction = shape_ & 0xfff;
        if (!voice_) {
          output_center_ = 0;
          output_gain_ = a.x_gain + ((b.x_gain - a.x_gain) * fraction >> 12);
        } else {
          output_center_ = a.z_center + static_cast<int32_t>(
              static_cast<int64_t>(b.z_center - a.z_center) * fraction >> 12);
          output_gain_ = a.z_gain + ((b.z_gain - a.z_gain) * fraction >> 12);
        }
      }
      break;

    case ATTRACTOR_ROSSLER:
      if (!voice_) {
        // x in [-1.65c, 2.08c].
        output_center_ = FIX24(0.22) * rossler_c_ >> 24;
        output_gain_ = SpanGain(rossler_c_, FIX24(1.86), 0);
      } else {
        // y in [-1.98c, 1.4c].
        output_center_ = -(FIX24(0.29) * rossler_c_ >> 24);
        output_gain_ = SpanGain(rossler_c_, FIX24(1.69), 0);
      }
      break;

    case ATTRACTOR_HALVORSEN:
      // Projection onto the plane perpendicular to (1, 1, 1), in which the
      // attractor is centered and spans about +/-13.8 (at a = 1.4; less at
      // larger a). Channel 1: (2x - y - z) / sqrt(6); channel 2, 90 degrees
      // further around: (y - z) / sqrt(2). Coefficients include the gain
      // (kOutputSpan / 13.8), in 8.24 x 16 bits.
      if (!voice_) {
        projection_[0] = 1805;
        projection_[1] = -902;
        projection_[2] = -902;
      } else {
        projection_[0] = 0;
        projection_[1] = 1563;
        projection_[2] = -1563;
      }
      break;

    default:
      // Thomas: half-range ~0.7/b in the chaotic random walk (b <= 0.10),
      // at most 4.8 otherwise. A few periodic windows (e.g. b = 0.128,
      // 0.073) are confined to one lattice cell, and come out offset.
      output_center_ = 0;
      if (thomas_b_ < FIX24(0.7 / 4.8)) {
        // kOutputSpan * b / 0.7, b in 16.16 (32-bit division only).
        output_gain_ = static_cast<int32_t>(kOutputSpan) * \
            (thomas_b_ >> 8) / 45875;
      } else {
        output_gain_ = static_cast<int32_t>(kOutputSpan * 10 / 48);
      }
      break;
  }
}

void Lorenz::Derivatives(const int32_t* s, int32_t* d) const {
  // s is 8.24, d is 12.20. Differences of state variables are formed in
  // 32 bits: they only overflow beyond the runaway limit, where the step is
  // discarded anyway (see Step()).
  int32_t x = s[0];
  int32_t y = s[1];
  int32_t z = s[2];
  switch (attractor_) {
    case ATTRACTOR_ROSSLER:
      d[0] = -((y >> 4) + (z >> 4));
      d[1] = (x >> 4) + Mul28(kRosslerA, y);
      d[2] = kRosslerB + Mul28(z, x - rossler_c_);
      break;

    case ATTRACTOR_HALVORSEN:
      d[0] = -Mul28(halvorsen_a_, x) - (y >> 2) - (z >> 2) - Mul28(y, y);
      d[1] = -Mul28(halvorsen_a_, y) - (z >> 2) - (x >> 2) - Mul28(z, z);
      d[2] = -Mul28(halvorsen_a_, z) - (x >> 2) - (y >> 2) - Mul28(x, x);
      break;

    case ATTRACTOR_THOMAS:
      d[0] = Sine1220(y) - Mul28(thomas_b_, x);
      d[1] = Sine1220(z) - Mul28(thomas_b_, y);
      d[2] = Sine1220(x) - Mul28(thomas_b_, z);
      break;

    default:
      d[0] = ((y >> 4) - (x >> 4)) * kLorenzSigma;
      // 1/16-scale state (see kLorenzShape): lorenz_rho_ is rho / 16.
      d[1] = (Mul28(x, lorenz_rho_ - z) << 4) - (y >> 4);
      d[2] = (Mul28(x, y) << 4) - Mul28(kLorenzBeta, z);
      break;
  }
}

bool Lorenz::Step(int32_t dt) {
  if (attractor_ == ATTRACTOR_LORENZ) {
    dt = static_cast<int32_t>(
        static_cast<int64_t>(dt) * lorenz_dt_scale_ >> 16);
  }
  if (dt > kAttractorMaxStep[attractor_]) {
    dt = kAttractorMaxStep[attractor_];
  }

  // Heun's method (explicit trapezoidal rule): an Euler predictor, then the
  // average of the derivatives at both ends of the step. Unlike forward
  // Euler, this stays close to the true dynamics at the large steps used at
  // high rates (Euler inflated Lorenz/Halvorsen by up to 15% and turned
  // periodic Rossler orbits chaotic).
  int32_t s[3] = { x_, y_, z_ };
  int32_t k1[3], k2[3], predicted[3];
  Derivatives(s, k1);
  int64_t p[3];
  for (int i = 0; i < 3; ++i) {
    p[i] = static_cast<int64_t>(s[i]) + Increment(dt, k1[i]);
  }
  if (!WithinLimits(p[0], p[1], p[2])) {
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    predicted[i] = static_cast<int32_t>(p[i]);
  }
  Derivatives(predicted, k2);
  int64_t next[3];
  for (int i = 0; i < 3; ++i) {
    // Halves first: k1 + k2 could exceed the 12.20 range.
    next[i] = static_cast<int64_t>(s[i]) +
        Increment(dt, (k1[i] >> 1) + (k2[i] >> 1));
  }
  if (!WithinLimits(next[0], next[1], next[2])) {
    return false;
  }
  x_ = next[0];
  y_ = next[1];
  z_ = next[2];
  return true;
}

void Lorenz::Process(const GateFlags* gate_flags, int16_t* out, size_t size) {
  // Same frequency curve as the standard LFO.
  uint32_t a = lut_lfo_increments[rate_ >> 8];
  uint32_t b = lut_lfo_increments[(rate_ >> 8) + 1];
  uint32_t increment = a + ((b - a) >> 1) * (rate_ & 0xff) / 128;
  // An increment of 2^32 is one cycle per sample: attractor time per sample
  // (8.24) = increment * time per cycle / 2^8.
  int32_t dt_per_sample = static_cast<int32_t>(
      static_cast<uint64_t>(increment) *
      kAttractorTimePerCycle[attractor_] >> 16);
  // Knob 4, at most every kShapeUpdatePeriod blocks.
  if (shape_update_countdown_) {
    --shape_update_countdown_;
  } else if (target_shape_ != shape_) {
    ApplyShape(target_shape_);
    shape_update_countdown_ = kShapeUpdatePeriod - 1;
  }

  const uint8_t shift = kAttractorStepShift;
  while (size--) {
    if (*gate_flags++ & GATE_FLAG_RISING) {
      Reset();
    }

    // One integration step every 2^shift samples at most.
    dt_accumulator_ += dt_per_sample;
    step_counter_ = (step_counter_ + 1) & ((1 << shift) - 1);
    if (step_counter_ == 0 && dt_accumulator_ >= kAttractorMinStep) {
      int32_t dt = dt_accumulator_;
      dt_accumulator_ = 0;
      if (!Step(dt)) {
        Reset();
      }
      // The previous ramp is complete: start the next one from its end.
      ramp_start_ = sample_;
      sample_ = ComputeSample();
      ramp_position_ = 0;
    }

    // Linear interpolation from the previous step's sample to the new one,
    // over the 2^shift samples until the next step.
    if (ramp_position_ < (1 << shift)) {
      ++ramp_position_;
      *out++ = ramp_start_ +
          ((sample_ - ramp_start_) * ramp_position_ >> shift);
    } else {
      *out++ = sample_;
    }
  }
}

}  // namespace peaks
