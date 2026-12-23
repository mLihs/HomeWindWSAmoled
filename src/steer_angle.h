#pragma once
/*
 * Bar angle for gyro steering, without ESP-IDF (host test: Homewind/tests/steer_angle_test.cpp).
 *
 * - Yaw rate: gyro projected on the low-passed accelerometer (points up), so the mounting of
 *   the Touch does not matter; right = clockwise seen from above = positive.
 * - Integrated with the sample times (trapezoid; a gap over 500 ms is left out). Bias: mean yaw
 *   rate of 2 s in which the rate stays within a band of 0.6 degrees per second, up to 2 degrees
 *   per second; after the first one it moves by at most 0.2 degrees per second per window.
 * - Then the bar steering logic of the Karoo app: warm-up, recentre, gap, safety recentre and
 *   "set straight". Whether a steer is held (the steer keys of the Karoo app) is not decided
 *   here: the caller, who maps the output to the steer, says so with every sample. While no
 *   steer is held and the bar is still (within 1 degree, the wobble of pedalling filtered
 *   out) for 3 s, the angle slowly becomes straight (the Karoo app: while within 3 degrees).
 * - While a finger is on the screen the output holds the last angle; the angle itself goes on,
 *   without either recentre. A warm-up waits for the finger to lift.
 */
#include <stdbool.h>
#include <stdint.h>
#include "homewind_steer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Same values as the Karoo app (SteerLogic.kt), so both devices steer alike. */
#define STEER_SETTLE_MS         3000u
#define STEER_RECENTRE_TAU_MS   5000.0f
#define STEER_GAP_MS            500u
#define STEER_WARMUP_MS         1500u
#define STEER_WARMUP_SAMPLES    25u
#define STEER_STUCK_MS          8000u
#define STEER_STILL_DEG         1.0f
#define STEER_STILL_TAU_MS      500.0f  /* low-pass of the heading for "the bar is still" */
#define STEER_STILL_RAW_DEG     2.0f    /* and the heading itself stays within this */

#define STEER_BIAS_SPREAD_DPS   0.6f    /* still: highest minus lowest rate of a window */
#define STEER_BIAS_MAX_DPS      2.0f    /* a larger mean is a turn, not the sensor's offset */
#define STEER_BIAS_STEP_DPS     0.2f    /* change per window once a bias is known */
#define STEER_BIAS_WINDOW_MS    2000u
#define STEER_GRAVITY_TAU_MS    1000.0f

typedef struct {
    float grav[3];          /* low-passed accelerometer */
    float heading;          /* integrated yaw, degrees, right positive, -180 .. 180 */
    float prev_raw;         /* yaw rate of the previous sample, deg/s, before bias */
    float bias;             /* deg/s */
    float bias_sum;
    float bias_min;         /* lowest and highest rate of the window */
    float bias_max;
    float centre;
    float angle;            /* relative to straight, degrees */
    float hold_ref;
    float quiet_lp;         /* low-passed heading */
    float quiet_ref;        /* where the bar is still */
    int64_t last_us;
    uint32_t bias_since_ms;
    uint32_t first_ms;
    uint32_t last_ms;
    uint32_t quiet_since_ms;
    uint32_t hold_still_since_ms;
    uint16_t bias_n;
    uint16_t samples;
    int16_t out_01deg;      /* output: angle, or held while touched */
    int16_t raw_01dps;      /* output: yaw rate before bias */
    uint8_t out_state;      /* output: steer_state_t */
    bool have_sample;
    bool have_bias;
    bool have_centre;
    bool quiet;
    bool hold_still;
    bool warmup;
} steer_angle_t;

/** Forget everything; the next sample starts the warm-up. */
void steer_angle_reset(steer_angle_t* s);

/** Yaw rate in deg/s, right positive: gyro (rad/s) on the direction of up (accelerometer, any unit). */
float steer_yaw_rate(const float gyro_rad_s[3], const float up[3]);

/** One new IMU sample: accelerometer (m/s^2), gyro (rad/s), sample time in microseconds.
 *  touch: a finger is on the screen. steering: the caller holds a steer from the output. */
void steer_angle_update(steer_angle_t* s, const float acc[3], const float gyro_rad_s[3],
                        int64_t now_us, bool touch, bool steering);

/** As steer_angle_update() with the yaw rate (deg/s, right positive, before bias) given. */
void steer_angle_step(steer_angle_t* s, float raw_dps, int64_t now_us, bool touch, bool steering);

/** The current bar position becomes straight. */
void steer_angle_set_straight(steer_angle_t* s);

#ifdef __cplusplus
}
#endif
