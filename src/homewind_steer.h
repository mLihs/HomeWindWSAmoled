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
 *        in its narrow mode and auto-rotation stays where it is. Off: the IMU setup of
 *        homewind_init() and auto-rotation again. The IMU task applies it at its next pass
 *        (switching on within 200 ms, off within 20 ms); without an IMU nothing happens.
 */
void homewind_steer_enable(bool on);

/**
 * @brief Last bar angle
 * @param angle_01deg 0.1 degrees, right positive (NULL allowed)
 * @param state steer_state_t (NULL allowed)
 * @return true while gyro steering runs; false: off or no IMU (angle 0, STEER_STATE_WARMUP)
 */
bool homewind_steer_read(int16_t* angle_01deg, uint8_t* state);

/** @brief The current bar position becomes straight (angle 0). */
void homewind_steer_set_straight(void);

/** @brief Last yaw rate before bias correction in 0.1 degrees per second, right positive (diagnostics). */
int16_t homewind_steer_raw_rate(void);

#ifdef __cplusplus
}
#endif
