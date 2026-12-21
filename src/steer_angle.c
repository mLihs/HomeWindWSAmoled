#include "steer_angle.h"
#include <math.h>
#include <string.h>

#define STEER_RAD_TO_DEG 57.29577951f

static float wrap180(float d)
{
    d = fmodf(d + 180.0f, 360.0f);
    if (d < 0.0f) d += 360.0f;
    return d - 180.0f;
}

static int16_t to_01(float v)
{
    float t = v * 10.0f;
    t = t >= 0.0f ? t + 0.5f : t - 0.5f;
    if (t > 32767.0f) return 32767;
    if (t < -32767.0f) return -32767;
    return (int16_t)t;
}

void steer_angle_reset(steer_angle_t* s)
{
    memset(s, 0, sizeof(*s));
    s->out_state = STEER_STATE_WARMUP;
    s->warmup = true;
    s->start_deg = STEER_START_DEG;
    s->release_deg = STEER_RELEASE_DEG;
}

void steer_angle_set_thresholds(steer_angle_t* s, float start_deg, float release_deg)
{
    s->start_deg = start_deg;
    s->release_deg = release_deg;
}

float steer_yaw_rate(const float gyro_rad_s[3], const float up[3])
{
    const float n2 = up[0] * up[0] + up[1] * up[1] + up[2] * up[2];
    if (n2 < 1e-6f) return 0.0f;
    const float dot = gyro_rad_s[0] * up[0] + gyro_rad_s[1] * up[1] + gyro_rad_s[2] * up[2];
    /* Positive about up is counter-clockwise seen from above, i.e. to the left. */
    return -dot / sqrtf(n2) * STEER_RAD_TO_DEG;
}

static void logic_update(steer_angle_t* s, uint32_t now)
{
    if (s->samples == 0) s->first_ms = now;
    if (s->samples < UINT16_MAX) s->samples++;
    s->warmup = now - s->first_ms < STEER_WARMUP_MS || s->samples < STEER_WARMUP_SAMPLES;
    if (s->warmup) s->have_centre = false;
    if (!s->have_centre) {
        s->centre = s->heading;
        s->have_centre = true;
        s->last_ms = now;
        s->quiet = true;
        s->quiet_since_ms = now;
        s->angle = 0.0f;
        return;
    }
    const uint32_t dt = now - s->last_ms;
    s->last_ms = now;
    float a = wrap180(s->heading - s->centre);

    if (dt > STEER_GAP_MS) {
        s->quiet = true;
        s->quiet_since_ms = now;
    }
    if (s->dir == 0 && fabsf(a) < STEER_DEADBAND_DEG) {
        if (!s->quiet) {
            s->quiet = true;
            s->quiet_since_ms = now;
        }
        if (now - s->quiet_since_ms >= STEER_SETTLE_MS && dt >= 1 && dt <= STEER_GAP_MS) {
            float k = (float)dt / STEER_RECENTRE_TAU_MS;
            if (k > 1.0f) k = 1.0f;
            s->centre = wrap180(s->centre + a * k);
            a -= a * k;
        }
    } else {
        s->quiet = false;
    }
    s->angle = a;

    /* Steering while the angle does not move for STEER_STUCK_MS is an offset (sensor step,
     * trainer turned), not steering: that position becomes straight. */
    if (s->dir != 0) {
        if (!s->hold_still || fabsf(a - s->hold_ref) > STEER_STILL_DEG) {
            s->hold_ref = a;
            s->hold_still_since_ms = now;
            s->hold_still = true;
        } else if (now - s->hold_still_since_ms >= STEER_STUCK_MS) {
            s->centre = s->heading;
            s->angle = 0.0f;
            s->dir = 0;
            s->hold_still = false;
            s->quiet = true;
            s->quiet_since_ms = now;
            return;
        }
    } else {
        s->hold_still = false;
    }

    if (s->dir == 0) {
        s->dir = a >= s->start_deg ? 1 : (a <= -s->start_deg ? -1 : 0);
    } else if (s->dir > 0) {
        s->dir = a <= -s->start_deg ? -1 : (a < s->release_deg ? 0 : 1);
    } else {
        s->dir = a >= s->start_deg ? 1 : (a > -s->release_deg ? 0 : -1);
    }
}

void steer_angle_step(steer_angle_t* s, float raw_dps, int64_t now_us, bool touch)
{
    const uint32_t now_ms = (uint32_t)(now_us / 1000);
    if (s->have_sample) {
        const float dt = (float)(now_us - s->last_us) * 1e-6f;
        s->heading = wrap180(s->heading + (0.5f * (s->prev_raw + raw_dps) - s->bias) * dt);
    }
    if (fabsf(raw_dps - s->bias) < STEER_BIAS_STILL_DPS) {
        if (s->bias_n == 0) {
            s->bias_since_ms = now_ms;
            s->bias_sum = 0.0f;
        }
        s->bias_sum += raw_dps;
        s->bias_n++;
        if (now_ms - s->bias_since_ms >= STEER_BIAS_WINDOW_MS) {
            s->bias = s->bias_sum / (float)s->bias_n;
            s->bias_n = 0;
        }
    } else {
        s->bias_n = 0;
    }
    s->prev_raw = raw_dps;
    s->last_us = now_us;
    s->have_sample = true;
    s->raw_01dps = to_01(raw_dps);

    logic_update(s, now_ms);

    if (s->warmup) {
        s->out_state = STEER_STATE_WARMUP;
        s->out_01deg = 0;
    } else if (touch) {
        s->out_state = STEER_STATE_HELD;
    } else {
        s->out_state = STEER_STATE_OK;
        s->out_01deg = to_01(s->angle);
    }
}

void steer_angle_update(steer_angle_t* s, const float acc[3], const float gyro_rad_s[3],
                        int64_t now_us, bool touch)
{
    if (!s->have_sample) {
        s->grav[0] = acc[0];
        s->grav[1] = acc[1];
        s->grav[2] = acc[2];
    } else {
        const float dt_ms = (float)(now_us - s->last_us) * 1e-3f;
        const float k = dt_ms / (STEER_GRAVITY_TAU_MS + dt_ms);
        for (int i = 0; i < 3; i++) s->grav[i] += (acc[i] - s->grav[i]) * k;
    }
    steer_angle_step(s, steer_yaw_rate(gyro_rad_s, s->grav), now_us, touch);
}

void steer_angle_set_straight(steer_angle_t* s)
{
    if (s->have_centre) s->centre = s->heading;
    s->angle = 0.0f;
    s->dir = 0;
    s->quiet = true;
    s->quiet_since_ms = s->last_ms;
    s->out_01deg = 0;
}
