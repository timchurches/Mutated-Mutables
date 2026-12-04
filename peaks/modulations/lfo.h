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

#ifndef PEAKS_MODULATIONS_LFO_H_
#define PEAKS_MODULATIONS_LFO_H_

#include "stmlib/stmlib.h"
#include "stmlib/algorithms/pattern_predictor.h"

#include "peaks/gate_processor.h"

namespace peaks {

struct FrequencyRatio {
  uint32_t p;
  uint32_t q;
};

enum LfoShape {
  LFO_SHAPE_SINE,
  LFO_SHAPE_TRIANGLE,
  LFO_SHAPE_SQUARE,
  LFO_SHAPE_STEPS,
  LFO_SHAPE_NOISE,
  LFO_SHAPE_LAST
};

enum WsmLfoShape {
  WSMLFO_SHAPE_FOLDED_SINE,
  WSMLFO_SHAPE_FOLDED_POWER_SINE,
  WSMLFO_SHAPE_OVERDRIVEN_SINE,
  WSMLFO_SHAPE_TRIANGLE,
  WSMLFO_SHAPE_SQUARE,
  WSMLFO_SHAPE_NOISE,
  WSMLFO_SHAPE_LAST
};

class Lfo {
 public:
  typedef int16_t (Lfo::*ComputeSampleFn)();

  Lfo() { }
  ~Lfo() { }

  void Init();
  void Process(const GateFlags* gate_flags, int16_t* out, size_t size);

  void Configure(uint16_t* parameter, ControlMode control_mode) {
    if (control_mode == CONTROL_MODE_HALF) {
      if (sync_) {
        set_shape_integer(parameter[0]);
        set_parameter(parameter[1] - 32768);
      } else {
        set_rate(parameter[0]);
        set_shape_parameter_preset(parameter[1]);
      }
      set_reset_phase(0);
      set_level(40960);
    } else {
      if (sync_) {
        set_level(parameter[0]);
        set_shape_integer(parameter[1]);
        set_parameter(parameter[2] - 32768);
        set_reset_phase(parameter[3] - 32768);
      } else {
        set_level(40960);
        set_rate(parameter[0]);
        set_shape_integer(parameter[1]);
        set_parameter(parameter[2] - 32768);
        set_reset_phase(parameter[3] - 32768);
      }
    }
  }

  inline void set_rate(uint16_t rate) {
    rate_ = rate;
  }

  inline void set_shape(LfoShape shape) {
    shape_ = shape;
  }

  inline void set_shape_integer(uint16_t value) {
    shape_ = static_cast<LfoShape>(value * LFO_SHAPE_LAST >> 16);
  }

  void set_shape_parameter_preset(uint16_t value);

  inline void set_parameter(int16_t parameter) {
    parameter_ = parameter;
  }

  inline void set_reset_phase(int16_t reset_phase) {
    reset_phase_ = static_cast<int32_t>(reset_phase) << 16;
  }

  inline void set_sync(bool sync) {
    if (!sync_ && sync) {
      pattern_predictor_.Init();
    }
    sync_ = sync;
  }

  inline void set_level(uint16_t level) {
    level_ = level >> 1;
  }

 private:
  int16_t ComputeSampleSine();
  int16_t ComputeSampleTriangle();
  int16_t ComputeSampleSquare();
  int16_t ComputeSampleSteps();
  int16_t ComputeSampleNoise();

  uint16_t rate_;
  LfoShape shape_;
  int16_t parameter_;
  int32_t reset_phase_;
  int32_t level_;

  bool sync_;
  uint32_t sync_counter_;
  stmlib::PatternPredictor<32, 8> pattern_predictor_;

  uint32_t phase_;
  uint32_t phase_increment_;

  uint32_t period_;
  uint32_t end_of_attack_;
  uint32_t attack_factor_;
  uint32_t decay_factor_;
  int16_t previous_parameter_;

  int32_t value_;
  int32_t next_value_;

  static ComputeSampleFn compute_sample_fn_table_[];

  DISALLOW_COPY_AND_ASSIGN(Lfo);
};

// Repeat for FM LFO
class FmLfo {
 public:
  typedef int16_t (FmLfo::*ComputeSampleFn)();

  FmLfo() { }
  ~FmLfo() { }

  void Init();
  void Process(const GateFlags* gate_flags, int16_t* out, size_t size);

  void Configure(uint16_t* parameter, ControlMode control_mode) {
    if (control_mode == CONTROL_MODE_HALF) {
      set_rate(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_reset_phase(0);
      set_level(65535);
    } else {
      set_level(65535);
      set_rate(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_fm_rate(parameter[2]);
      set_fm_depth(parameter[3]);
    }
  }

  inline void set_rate(uint16_t rate) {
    rate_ = rate;
  }

  inline void set_shape(LfoShape shape) {
    shape_ = shape;
  }

  inline void set_shape_integer(uint16_t value) {
    shape_ = static_cast<LfoShape>(value * LFO_SHAPE_LAST >> 16);
  }

  void set_shape_parameter_preset(uint16_t value);

  inline void set_fm_rate(uint16_t fm_rate) {
    fm_rate_ = fm_rate;
  }

  inline void set_fm_depth(uint16_t fm_depth) {
    if (fm_depth < 32768) {
      fm_depth_ = (32767 - fm_depth) << 1;
      fm_parameter_ = 0;
    } else {
      fm_depth_ = (fm_depth - 32768) << 1;
      fm_parameter_ = 16383;
    }
  }

  inline void set_parameter(int16_t parameter) {
    parameter_ = parameter;
  }

  inline void set_reset_phase(int16_t reset_phase) {
    reset_phase_ = static_cast<int32_t>(reset_phase) << 16;
  }

  inline void set_level(uint16_t level) {
    level_ = level >> 1;
  }

  inline void set_mod_type(bool mod_type) {
    random_mod_ = mod_type;
  }


 private:
  int16_t ComputeSampleSine();
  int16_t ComputeSampleTriangle();
  int16_t ComputeSampleSquare();
  int16_t ComputeSampleSteps();
  int16_t ComputeSampleNoise();
  int16_t ComputeModulation();

  uint16_t rate_;
  LfoShape shape_;
  int16_t parameter_;
  int32_t reset_phase_;
  int32_t level_;

  uint32_t phase_;
  uint32_t phase_increment_;

  uint16_t fm_rate_;
  uint16_t fm_depth_;
  int16_t fm_parameter_;
  int32_t fm_reset_phase_;

  uint32_t fm_phase_;
  uint32_t fm_phase_increment_;
  int16_t fm_delta_ ;

  bool random_mod_ ;

  uint32_t period_;
  uint32_t end_of_attack_;
  uint32_t attack_factor_;
  uint32_t decay_factor_;
  int16_t previous_parameter_;

  int32_t value_;
  int32_t next_value_;

  int32_t fm_value_;
  int32_t fm_next_value_;

  static ComputeSampleFn compute_sample_fn_table_[];

  DISALLOW_COPY_AND_ASSIGN(FmLfo);
};

//////////////////////////////
// And repeat again for waveshape modulated LFO
class WsmLfo {
 public:
  typedef int16_t (WsmLfo::*ComputeSampleFn)();

  WsmLfo() { }
  ~WsmLfo() { }

  void Init();
  void Process(const GateFlags* gate_flags, int16_t* out, size_t size);

  void Configure(uint16_t* parameter, ControlMode control_mode) {
    if (control_mode == CONTROL_MODE_HALF) {
      set_rate(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_reset_phase(0);
      set_level(65535);
    } else {
      set_rate(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_reset_phase(0);
      set_level(65535);
      set_wsm_rate(parameter[2]);
      set_wsm_depth(parameter[3]);
    }
  }

  inline void set_rate(uint16_t rate) {
    rate_ = rate;
  }

  inline void set_shape(WsmLfoShape shape) {
    shape_ = shape;
  }

  inline void set_shape_integer(uint16_t value) {
    shape_ = static_cast<WsmLfoShape>(value * WSMLFO_SHAPE_LAST >> 16);
  }

  void set_shape_parameter_preset(uint16_t value);

  inline void set_wsm_rate(uint16_t wsm_rate) {
    wsm_rate_ = wsm_rate;
  }

  inline void set_wsm_depth(uint16_t wsm_depth) {
    if (wsm_depth < 32768) {
      wsm_depth_ = (32767 - wsm_depth) << 1;
      wsm_parameter_ = 0;
    } else {
      wsm_depth_ = (wsm_depth - 32768) << 1;
      wsm_parameter_ = 16383;
    }
  }

  inline void set_parameter(int16_t parameter) {
    parameter_ = parameter;
  }

  inline void set_reset_phase(int16_t reset_phase) {
    reset_phase_ = static_cast<int32_t>(reset_phase) << 16;
  }

  inline void set_level(uint16_t level) {
    level_ = level >> 1;
  }

  inline void set_mod_type(bool mod_type) {
    random_mod_ = mod_type;
  }

 private:
  int16_t ComputeSampleFoldedSine();
  int16_t ComputeSampleFoldedPowerSine();
  int16_t ComputeSampleOverdrivenSine();
  int16_t ComputeSampleTriangle();
  int16_t ComputeSampleSquare();
  int16_t ComputeSampleNoise();
  int16_t ComputeModulation();

  uint16_t rate_;
  WsmLfoShape shape_;
  int16_t parameter_;
  int32_t reset_phase_;
  int32_t level_;

  uint16_t wsm_rate_;
  uint16_t wsm_depth_;
  int16_t wsm_parameter_;
  int32_t wsm_reset_phase_;

  uint32_t wsm_phase_;
  uint32_t wsm_phase_increment_;
  int16_t wsm_delta_ ;

  bool random_mod_ ;

  uint32_t phase_;
  uint32_t phase_increment_;

  uint32_t period_;
  uint32_t end_of_attack_;
  uint32_t attack_factor_;
  uint32_t decay_factor_;
  int16_t previous_parameter_;

  int32_t value_;
  int32_t next_value_;

  int32_t wsm_value_;
  int32_t wsm_next_value_;

  static ComputeSampleFn compute_sample_fn_table_[];

  DISALLOW_COPY_AND_ASSIGN(WsmLfo);
};

//////////////////////////////////
// And repeat again for audio-rate PLL oscillators
class Plo {
 public:
  typedef int16_t (Plo::*ComputeSampleFn)();

  Plo() { }
  ~Plo() { }

  void Init();
  void Process(const GateFlags* gate_flags, int16_t* out, size_t size);

  void Configure(uint16_t* parameter, ControlMode control_mode) {
    if (control_mode == CONTROL_MODE_HALF) {
      set_pitch_coefficient(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_level(65535);
    } else {
      set_pitch_coefficient(parameter[0]);
      set_shape_parameter_preset(parameter[1]);
      set_level(65535);
      set_wsm_rate(parameter[2]);
      set_wsm_depth(parameter[3]);
    }
  }

  inline void set_rate(uint16_t rate) {
    rate_ = rate;
  }

  inline void set_shape(WsmLfoShape shape) {
    shape_ = shape;
  }

  inline void set_shape_integer(uint16_t value) {
    shape_ = static_cast<WsmLfoShape>(value * WSMLFO_SHAPE_LAST >> 16);
  }

  void set_shape_parameter_preset(uint16_t value);

  void set_pitch_coefficient(uint16_t value);

  inline void set_sync(bool sync) {
    if (!sync_ && sync) {
      pattern_predictor_.Init();
    }
    sync_ = sync;
  }

  inline void set_wsm_rate(uint16_t wsm_rate) {
    wsm_rate_ = wsm_rate;
  }

  inline void set_wsm_depth(uint16_t wsm_depth) {
      wsm_depth_ = wsm_depth;
  }

  inline void set_parameter(int16_t parameter) {
    parameter_ = parameter;
  }

  // inline void set_reset_phase(int16_t reset_phase) {
  //   reset_phase_ = static_cast<int32_t>(reset_phase) << 16;
  // }

  inline void set_level(uint16_t level) {
    level_ = level >> 1;
  }

  // inline void set_mod_type(bool mod_type) {
  //   random_mod_ = mod_type;
  // }

 private:
  int16_t ComputeSampleFoldedSine();
  int16_t ComputeSampleFoldedPowerSine();
  int16_t ComputeSampleOverdrivenSine();
  int16_t ComputeSampleTriangle();
  int16_t ComputeSampleSquare();
  int16_t ComputeSampleNoise();
  int16_t ComputeModulationSine();

  uint16_t rate_;
  WsmLfoShape shape_;
  int16_t parameter_;
  int32_t reset_phase_;
  int32_t level_;

  uint16_t wsm_rate_;
  uint16_t wsm_depth_;
  int16_t wsm_parameter_;

  uint32_t wsm_phase_;
  uint32_t wsm_phase_increment_;

  bool sync_;
  uint32_t sync_counter_;
  stmlib::PatternPredictor<32, 8> pattern_predictor_;

  uint32_t phase_;
  uint32_t phase_increment_;

  uint32_t period_;
  uint32_t end_of_attack_;
  uint32_t attack_factor_;
  uint32_t decay_factor_;
  int16_t previous_parameter_;

  int32_t value_;
  int32_t next_value_;

  int32_t wsm_value_;
  int32_t wsm_next_value_;

  int8_t pitch_multiplier_ ;

  static ComputeSampleFn compute_sample_fn_table_[];

  DISALLOW_COPY_AND_ASSIGN(Plo);
};

enum AttractorType {
  ATTRACTOR_LORENZ,
  ATTRACTOR_ROSSLER,
  ATTRACTOR_HALVORSEN,
  ATTRACTOR_THOMAS,
  ATTRACTOR_LAST
};

// Chaotic attractor modulation source (Lorenz, Rossler, Halvorsen, Thomas).
//
// Controls: knob 1 rate, knob 2 attractor type. In full control mode, knob 3
// sets the output level and knob 4 the "shape" parameter of each attractor.
// For all of them, knob 4 goes from a simple repeating pattern (fully left)
// to full chaos (fully right):
//   Lorenz:    rho from 250 to 28 (exponential): a simple symmetric cycle,
//              near-alternation of the lobes, a periodic window (2 loops in
//              each lobe, 147-166), faster then slower lobe switching, and
//              classic two-lobe chaos.
//   Rossler:   c from 2.5 (period 1), through period doubling (2, 4), to
//              chaos (above ~4.2, with periodic windows), up to 7.5.
//   Halvorsen: a from 2.2 (3-peak repeating pattern), through 6-peak
//              patterns, to chaos (below ~1.55), down to 1.3.
//   Thomas:    b from 0.175 (3-peak repeating pattern), through chaotic
//              bands and periodic windows, to 0.05 (chaotic random walk).
// In split mode, knob 4 is not available: it is set fully right.
//
// Channel 1 outputs x; channel 2 outputs z (Lorenz) or y (Rossler, Thomas).
// Halvorsen is viewed along its (1, 1, 1) symmetry axis, channel 2 from 90
// degrees further around: the two outputs are uncorrelated.
// A rising gate resets the attractor to its initial conditions.
class Lorenz {
 public:
  Lorenz() { }
  ~Lorenz() { }

  void Init();
  void Process(const GateFlags* gate_flags, int16_t* out, size_t size);

  void Configure(uint16_t* parameter, ControlMode control_mode) {
    set_rate(parameter[0]);
    AttractorType attractor = static_cast<AttractorType>(
        parameter[1] * ATTRACTOR_LAST >> 16);
    // The shape is set first, so that an attractor change applies it at once.
    if (control_mode == CONTROL_MODE_HALF) {
      set_level(65535);
      set_shape(65535);  // Fully right: the most chaotic setting.
    } else {
      set_level(parameter[2]);
      set_shape(parameter[3]);
    }
    set_attractor(attractor);
  }

  inline void set_rate(uint16_t rate) {
    rate_ = rate;
  }

  inline void set_attractor(AttractorType attractor) {
    if (attractor != attractor_) {
      // State from one system can lie far outside the basin of another one,
      // so restart from the new attractor's initial conditions.
      attractor_ = attractor;
      // Parameters and output scaling for the new attractor, before Reset(),
      // which uses the scaling.
      ApplyShape(target_shape_);
      Reset();
    }
  }

  inline void set_level(uint16_t level) {
    level_ = level >> 1;
  }

  inline void set_voice(bool voice) {
    if (voice != voice_) {
      voice_ = voice;
      UpdateOutputScaling();
    }
  }

  // Sets the knob 4 parameter (see above). Applied by Process(), at most
  // every kShapeUpdatePeriod blocks: recomputing the parameters and output
  // scaling costs ~500 cycles, and the pot scanning can deliver a new value
  // on every block while the knob turns.
  inline void set_shape(uint16_t value) {
    target_shape_ = value;
  }

 private:
  // Restarts from the initial conditions (gate, attractor change, runaway).
  void Reset();
  // Output sample for the current state, scaled and with level applied.
  int16_t ComputeSample() const;
  void ApplyShape(uint16_t value);
  void UpdateOutputScaling();
  // Time derivatives of the current attractor at state s (8.24), as 12.20.
  void Derivatives(const int32_t* s, int32_t* d) const;
  // One integration step; returns false if the state runs away.
  bool Step(int32_t dt);

  // State variables, signed 8.24 fixed point.
  int32_t x_, y_, z_;
  // Elapsed integration time not yet applied to the state (8.24).
  int32_t dt_accumulator_;
  uint16_t rate_;
  int32_t level_;
  // Output interpolation: a linear ramp from ramp_start_ to sample_ (the
  // sample for the current state).
  int16_t sample_;
  int16_t ramp_start_;
  uint8_t ramp_position_;
  uint8_t step_counter_;  // Samples since the last step slot.
  AttractorType attractor_;
  bool voice_;

  // Attractor parameters, 8.24, derived from knob 4. Only those of the
  // current attractor are up to date.
  uint16_t shape_;  // Value the parameters were computed from.
  uint16_t target_shape_;  // Latest knob 4 value.
  uint8_t shape_update_countdown_;  // Blocks until the next update allowed.
  int32_t lorenz_rho_;  // rho / 16 (the state is stored at 1/16 scale).
  int32_t lorenz_dt_scale_;  // sqrt(28 / rho), 16.16: keeps the speed constant.
  int32_t rossler_c_;
  int32_t thomas_b_;
  int32_t halvorsen_a_;

  // Output = (state - center) * gain, or for Halvorsen, the dot product of
  // the state with projection_ (coefficients include the gain).
  int32_t output_center_;
  int32_t output_gain_;
  int32_t projection_[3];

  DISALLOW_COPY_AND_ASSIGN(Lorenz);
};

}  // namespace peaks

#endif  // PEAKS_MODULATIONS_LFO_H_
