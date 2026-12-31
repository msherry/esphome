#pragma once

#include "esphome/core/component.h"
#include "esphome/core/log.h"

#include <cstdint>

namespace esphome {
namespace pid_controller {

class PIDController : public Component {
 public:
  PIDController() = default;
  PIDController(float kp, float ki, float kd, float out_min, float out_max);

  void setup() override;
  void reset();

  float update(float setpoint, float measured, uint32_t now_ms, float lo, float hi);
  float get_proportional();
  float get_integral();
  float get_derivative();
  float get_error();

  void set_kp(float kp) { kp_ = kp; }
  void set_ki(float ki) { ki_ = ki; }
  void set_kd(float kd) { kd_ = kd; }
  void set_output_limits(float out_min, float out_max);
  void set_in_band_gain_lower(float gain) { gain_lower_ = gain; }
  void set_in_band_gain_upper(float gain) { gain_upper_ = gain; }

 protected:
  float calculate_error(float setpoint, float measured, float lo, float hi);

  float kp_;
  float ki_;
  float kd_;
  float gain_lower_ = 0.3;
  float gain_upper_ = 0.2;

  float integral_ = 0;
  float prev_error_ = 0;
  float last_output_ = 0;

  float out_min_;
  float out_max_;

  uint32_t last_time_ = 0;
  float last_p_ = 0;
  float last_i_ = 0;
  float last_d_ = 0;

  float INTEGRAL_LIMIT;
};

}  // namespace pid_controller
}  // namespace esphome
