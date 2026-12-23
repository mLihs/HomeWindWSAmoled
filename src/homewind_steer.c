#include "homewind_steer.h"
#include "steer_angle.h"
#include "qmi8658c.h"
#include "FT3168.h"
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"

#define QMI8658_CTRL5_GLPF_EN   0x10
#define QMI8658_STATUS0_GDA     0x02
/* Scale of qmi8658_config_reg(0): 8 g, 1024 dps */
#define STEER_ACC_PER_LSB       (9.807f / 4096.0f)
#define STEER_GYRO_PER_LSB      (3.14159265f / 180.0f / 32.0f)

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool s_want;
static volatile bool s_straight;
static volatile bool s_rot180;
static volatile bool s_steering;

/* IMU task only */
static bool s_on;
static steer_angle_t s_angle;
static int64_t s_sample_us;     /* last IMU sample taken */
static float s_gyro[3];         /* its gyro, rad/s */

/* Under s_mux */
static int16_t s_pub_angle;
static int16_t s_pub_rate;
static int16_t s_pub_gyro[3];
static int16_t s_pub_grav[3];
static uint8_t s_pub_state;
static bool s_pub_on;
static int64_t s_pub_us;        /* s_sample_us as published */

void homewind_steer_enable(bool on)
{
    s_want = on;
}

void homewind_steer_set_rotation(bool rotated_180)
{
    s_rot180 = rotated_180;
}

void homewind_steer_set_steering(bool held)
{
    s_steering = held;
}

bool homewind_steer_read(int16_t* angle_01deg, uint8_t* state)
{
    portENTER_CRITICAL(&s_mux);
    const int16_t angle = s_pub_angle;
    const uint8_t st = s_pub_state;
    const bool on = s_pub_on;
    const int64_t pub_us = s_pub_us;
    portEXIT_CRITICAL(&s_mux);
    /* No sample for STEER_GAP_MS (also when the IMU task stopped): no angle rather than an old one. */
    const bool stale = on && esp_timer_get_time() - pub_us >= (int64_t)STEER_GAP_MS * 1000;
    if (angle_01deg) *angle_01deg = stale ? 0 : angle;
    if (state) *state = stale ? (uint8_t)STEER_STATE_WARMUP : st;
    return on;
}

void homewind_steer_set_straight(void)
{
    s_straight = true;
}

int16_t homewind_steer_raw_rate(void)
{
    portENTER_CRITICAL(&s_mux);
    const int16_t rate = s_pub_rate;
    portEXIT_CRITICAL(&s_mux);
    return rate;
}

void homewind_steer_raw(int16_t gyro_01dps[3], int16_t grav_mg[3])
{
    portENTER_CRITICAL(&s_mux);
    for (int i = 0; i < 3; i++) {
        gyro_01dps[i] = s_pub_gyro[i];
        grav_mg[i] = s_pub_grav[i];
    }
    portEXIT_CRITICAL(&s_mux);
}

static void publish(void)
{
    int16_t gyro[3];
    int16_t grav[3];
    for (int i = 0; i < 3; i++) {
        gyro[i] = s_on && s_angle.have_sample ? (int16_t)(s_gyro[i] * (1800.0f / 3.14159265f)) : 0;
        grav[i] = s_on ? (int16_t)(s_angle.grav[i] * (1000.0f / 9.807f)) : 0;
    }
    portENTER_CRITICAL(&s_mux);
    for (int i = 0; i < 3; i++) {
        s_pub_gyro[i] = gyro[i];
        s_pub_grav[i] = grav[i];
    }
    s_pub_angle = s_angle.out_01deg;
    s_pub_rate = s_angle.raw_01dps;
    s_pub_state = s_angle.out_state;
    s_pub_on = s_on;
    s_pub_us = s_sample_us;
    portEXIT_CRITICAL(&s_mux);
}

/* Sensors off while the low-pass changes, as in qmi8658_config_reg(). Gyro LPF mode 0 is
 * 2.66 % of the 250 Hz ODR, about 6.7 Hz: below the 25 Hz Nyquist limit of the 50 Hz reads. */
static void steer_imu_config(bool on)
{
    qmi8658_config_reg(0);
    if (on) {
        unsigned char ctrl5 = 0;
        qmi8658_read_reg(Qmi8658Register_Ctrl5, &ctrl5, 1);
        ctrl5 = (unsigned char)((ctrl5 & 0x0f) | G_LSP_MODE_0 | QMI8658_CTRL5_GLPF_EN);
        qmi8658_write_reg(Qmi8658Register_Ctrl5, ctrl5);
    }
    qmi8658_enableSensors(QMI8658_ACCGYR_ENABLE);
}

/* Called by the IMU task, the only reader of the IMU. Returns true while steering owns it:
 * then the caller calls again after 20 ms and shows the display in *rot180 instead of
 * auto-rotating it. */
bool steer_imu_poll(bool touch, bool* rot180)
{
    const bool want = s_want;
    if (want != s_on) {
        steer_imu_config(want);
        s_on = want;
        s_straight = false;
        s_sample_us = esp_timer_get_time();
        steer_angle_reset(&s_angle);
        publish();
    }
    if (!s_on) return false;
    *rot180 = s_rot180;

    if (s_straight) {
        s_straight = false;
        steer_angle_set_straight(&s_angle);
    }
    /* Read errors and "no new data" skip the sample; the next one spans the gap. Without a
     * sample for STEER_GAP_MS the angle is not known: back to the warm-up (angle 0), also
     * when the next sample ends the gap. */
    uint8_t status = 0;
    uint8_t b[12];
    if (I2C_read_buff(QMI8658_SLAVE_ADDR_H, Qmi8658Register_Status0, &status, 1) == ESP_OK &&
        (status & QMI8658_STATUS0_GDA) &&
        I2C_read_buff(QMI8658_SLAVE_ADDR_H, Qmi8658Register_Ax_L, b, sizeof(b)) == ESP_OK) {
        const int64_t now_us = esp_timer_get_time();
        if (now_us - s_sample_us >= (int64_t)STEER_GAP_MS * 1000) steer_angle_reset(&s_angle);
        float acc[3];
        float* const gyro = s_gyro;
        for (int i = 0; i < 3; i++) {
            acc[i] = (float)(int16_t)((uint16_t)b[2 * i] | ((uint16_t)b[2 * i + 1] << 8)) * STEER_ACC_PER_LSB;
            gyro[i] = (float)(int16_t)((uint16_t)b[6 + 2 * i] | ((uint16_t)b[7 + 2 * i] << 8)) * STEER_GYRO_PER_LSB;
        }
        steer_angle_update(&s_angle, acc, gyro, now_us, touch, s_steering);
        s_sample_us = now_us;
    } else if (esp_timer_get_time() - s_sample_us >= (int64_t)STEER_GAP_MS * 1000) {
        steer_angle_reset(&s_angle);
    }
    publish();
    return true;
}
