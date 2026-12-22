#pragma once
/*
 * Bar angle for gyro steering, without ESP-IDF (host test: Homewind/tests/steer_angle_test.cpp).
 *
 * - Yaw rate: gyro projected on the low-passed accelerometer (points up), so the mounting of
 *   the Touch does not matter; right = clockwise seen from above = positive.
 * - Integrated with the sample times (trapezoid; a gap over 500 ms is left out). Bias: mean yaw rate of 2 s in which every
 *   sample stays within 1 degree per second of the current bias.
 * - Then the bar steering logic of the Karoo app: warm-up, dead band, recentre, gap, safety
 *   recentre and "set straight". The steer keys of the Karoo app (10 / 7 degrees) are replaced by
 *   the firmware's steer thresholds (steer_angle_set_thresholds(), default start 4 and release 3
 *   degrees).
 * - While a finger is on the screen the output holds the last angle; the angle itself goes on,
 *   without the safety recentre, and "steering active" stays as it was. A warm-up waits for
 *   the finger to lift.
 */
#include <stdbool.h>
#include <stdint.h>
#include "homewind_steer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Same values as the Karoo app (SteerLogic.kt), so both devices steer alike. */
#define STEER_DEADBAND_DEG      3.0f
#define STEER_SETTLE_MS         3000u
#define STEER_RECENTRE_TAU_MS   5000.0f
#define STEER_GAP_MS            500u
#define STEER_WARMUP_MS         1500u
#define STEER_WARMUP_SAMPLES    25u
#define STEER_STUCK_MS          8000u
#define STEER_STILL_DEG         1.0f
/* Steering ends after this long below the release angle: whoever steers from out_01deg smooths
 * it and does not see a shorter dip. */
#define STEER_RELEASE_MS        500u

/* Steering active from start, until below release: defaults of steer_angle_reset(); the firmware
 * sets its own with steer_angle_set_thresholds(). */
#define STEER_START_DEG         4.0f
#define STEER_RELEASE_DEG       3.0f

#define STEER_BIAS_STILL_DPS    1.0f
#define STEER_BIAS_WINDOW_MS    2000u
#define STEER_GRAVITY_TAU_MS    1000.0f

typedef struct {
    float grav[3];          /* low-passed accelerometer */
    float heading;          /* integrated yaw, degrees, right positive, -180 .. 180 */
    float prev_raw;         /* yaw rate of the previous sample, deg/s, before bias */
    float bias;             /* deg/s */
    float bias_sum;
    float centre;
    float angle;            /* relative to straight, degrees */
    float hold_ref;
    float start_deg;        /* steering active from */
    float release_deg;      /* until below */
    int64_t last_us;
    uint32_t bias_since_ms;
    uint32_t first_ms;
    uint32_t last_ms;
    uint32_t quiet_since_ms;
    uint32_t hold_still_since_ms;
    uint32_t below_since_ms;
    uint16_t bias_n;
    uint16_t samples;
    int16_t out_01deg;      /* output: angle, or held while touched */
    int16_t raw_01dps;      /* output: yaw rate before bias */
    uint8_t out_state;      /* output: steer_state_t */
    int8_t dir;             /* -1 left, 0 none, 1 right (steering active) */
    bool have_sample;
    bool have_centre;
    bool quiet;
    bool hold_still;
    bool below;             /* steering active, angle below release since below_since_ms */
    bool warmup;
} steer_angle_t;

/** Forget everything (thresholds back to STEER_START_DEG / STEER_RELEASE_DEG); the next sample
 *  starts the warm-up. */
void steer_angle_reset(steer_angle_t* s);

/** Steering active from start_deg until below release_deg (release_deg < start_deg); from the
 *  next sample on. */
void steer_angle_set_thresholds(steer_angle_t* s, float start_deg, float release_deg);

/** Yaw rate in deg/s, right positive: gyro (rad/s) on the direction of up (accelerometer, any unit). */
float steer_yaw_rate(const float gyro_rad_s[3], const float up[3]);

/** One new IMU sample: accelerometer (m/s^2), gyro (rad/s), sample time in microseconds. */
void steer_angle_update(steer_angle_t* s, const float acc[3], const float gyro_rad_s[3],
                        int64_t now_us, bool touch);

/** As steer_angle_update() with the yaw rate (deg/s, right positive, before bias) given. */
void steer_angle_step(steer_angle_t* s, float raw_dps, int64_t now_us, bool touch);

/** The current bar position becomes straight. */
void steer_angle_set_straight(steer_angle_t* s);

#ifdef __cplusplus
}
#endif
