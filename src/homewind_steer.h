#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Gyro steering: bar angle from the QMI8658 with the Touch on the handlebar
 * ============================================================================ */

typedef enum {
    STEER_STATE_WARMUP = 0,    /* just switched on (or off): angle 0 */
    STEER_STATE_OK,            /* angle follows the bar */
    STEER_STATE_HELD           /* finger on the screen: last angle held */
} steer_state_t;

/**
 * @brief Gyro steering on or off. On: the IMU task reads the IMU at 50 Hz with the gyro low-pass
 *        in its narrow mode, turns the display to the orientation of homewind_steer_set_rotation()
 *        and auto-rotation stays locked. Off: the IMU setup of homewind_init() and auto-rotation
 *        again, starting from the orientation shown. The IMU task applies it at its next pass
 *        (switching on within 200 ms, off within 20 ms); without an IMU nothing happens.
 */
void homewind_steer_enable(bool on);

/**
 * @brief Display orientation while gyro steering is on: false normal (default), true 180 degrees.
 *        Any task; while on, the IMU task applies a change within 20 ms (lcd_set_rotation()).
 */
void homewind_steer_set_rotation(bool rotated_180);

/**
 * @brief Whether the caller holds a steer from the angle of homewind_steer_read() (default false);
 *        to be kept up to date. A steer held for 8 s without the angle moving (and no finger on
 *        the screen) is taken as an offset: that position becomes straight (angle 0). While no
 *        steer is held, an angle within 3 degrees of straight slowly becomes straight.
 *        Any task; used from the IMU task's next sample on.
 */
void homewind_steer_set_steering(bool held);

/**
 * @brief Last bar angle
 * @param angle_01deg 0.1 degrees, right positive (NULL allowed)
 * @param state steer_state_t (NULL allowed)
 * @return true while gyro steering runs; false: off or no IMU (angle 0, STEER_STATE_WARMUP).
 *         Without an IMU sample for 500 ms the angle is 0 and the state STEER_STATE_WARMUP.
 */
bool homewind_steer_read(int16_t* angle_01deg, uint8_t* state);

/** @brief The current bar position becomes straight (angle 0). */
void homewind_steer_set_straight(void);

/** @brief Last yaw rate before bias correction in 0.1 degrees per second, right positive (diagnostics). */
int16_t homewind_steer_raw_rate(void);

#ifdef __cplusplus
}
#endif
