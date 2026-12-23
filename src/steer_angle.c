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
}

float steer_yaw_rate(const float gyro_rad_s[3], const float up[3])
{
    const float n2 = up[0] * up[0] + up[1] * up[1] + up[2] * up[2];
    if (n2 < 1e-6f) return 0.0f;
    const float dot = gyro_rad_s[0] * up[0] + gyro_rad_s[1] * up[1] + gyro_rad_s[2] * up[2];
    /* Positive about up is counter-clockwise seen from above, i.e. to the left. */
    return -dot / sqrtf(n2) * STEER_RAD_TO_DEG;
}

static void logic_update(steer_angle_t* s, uint32_t now, bool touch, bool steering)
{
    /* A finger may hold the bar off straight: the warm-up starts when it lifts. */
    if (s->warmup && touch) {
        s->samples = 0;
        s->have_centre = false;
        return;
    }
    if (s->samples == 0) s->first_ms = now;
    if (s->samples < UINT16_MAX) s->samples++;
    s->warmup = now - s->first_ms < STEER_WARMUP_MS || s->samples < STEER_WARMUP_SAMPLES;
    if (s->warmup) s->have_centre = false;
    if (!s->have_centre) {
        s->centre = s->heading;
        s->have_centre = true;
        s->last_ms = now;
        s->quiet = false;
        s->quiet_lp = s->heading;
        s->angle = 0.0f;
        return;
    }
    const uint32_t dt = now - s->last_ms;
    s->last_ms = now;
    float a = wrap180(s->heading - s->centre);

    /* The heading without the wobble of pedalling: what "the bar is still" is judged by. */
    if (dt > STEER_GAP_MS) {
        s->quiet = false;
        s->quiet_lp = s->heading;
    } else {
        const float k = (float)dt / (STEER_STILL_TAU_MS + (float)dt);
        s->quiet_lp = wrap180(s->quiet_lp + wrap180(s->heading - s->quiet_lp) * k);
    }
    /* No steer held and the bar still for STEER_SETTLE_MS: where it stands slowly becomes
     * straight, at any angle (the caller's start angle is above it). A bar that moves is
     * left alone: it may be on its way to a steer (a quick move shows at once, before the
     * low-pass follows). Not while a finger is on the screen, as below. */
    if (!steering && !touch) {
        if (!s->quiet || fabsf(wrap180(s->quiet_lp - s->quiet_ref)) > STEER_STILL_DEG ||
            fabsf(wrap180(s->heading - s->quiet_ref)) > STEER_STILL_RAW_DEG) {
            s->quiet = true;
            s->quiet_since_ms = now;
            s->quiet_ref = s->quiet_lp;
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

    /* A steer held while the angle does not move for STEER_STUCK_MS is an offset (sensor step,
     * trainer turned), not steering: that position becomes straight. Not while a finger is on
     * the screen: it may hold the bar off straight, and the time starts again when it lifts. */
    if (steering && !touch) {
        if (!s->hold_still || fabsf(a - s->hold_ref) > STEER_STILL_DEG) {
            s->hold_ref = a;
            s->hold_still_since_ms = now;
            s->hold_still = true;
        } else if (now - s->hold_still_since_ms >= STEER_STUCK_MS) {
            s->centre = s->heading;
            s->angle = 0.0f;
            s->hold_still = false;
            s->quiet = false;
            s->quiet_lp = s->heading;
        }
    } else {
        s->hold_still = false;
    }
}

void steer_angle_step(steer_angle_t* s, float raw_dps, int64_t now_us, bool touch, bool steering)
{
    const uint32_t now_ms = (uint32_t)(now_us / 1000);
    /* A gap longer than STEER_GAP_MS is not integrated: the rate in it is not known. */
    if (s->have_sample && now_us - s->last_us <= (int64_t)STEER_GAP_MS * 1000) {
        const float dt = (float)(now_us - s->last_us) * 1e-6f;
        s->heading = wrap180(s->heading + (0.5f * (s->prev_raw + raw_dps) - s->bias) * dt);
    }
    /* Still: the rate stays within a band of STEER_BIAS_SPREAD_DPS for STEER_BIAS_WINDOW_MS,
     * wherever that band lies (the sensor's offset is not known beforehand). A sample outside,
     * or one after a gap, starts a new window. The first mean is taken as it is, later ones
     * move the bias by at most STEER_BIAS_STEP_DPS: the offset changes slowly, a slow turn
     * must not become it. */
    if (now_us - s->last_us > (int64_t)STEER_GAP_MS * 1000) s->bias_n = 0;
    if (s->bias_n != 0) {
        const float lo = raw_dps < s->bias_min ? raw_dps : s->bias_min;
        const float hi = raw_dps > s->bias_max ? raw_dps : s->bias_max;
        if (hi - lo > STEER_BIAS_SPREAD_DPS) s->bias_n = 0;
    }
    if (s->bias_n == 0) {
        s->bias_since_ms = now_ms;
        s->bias_sum = 0.0f;
        s->bias_min = raw_dps;
        s->bias_max = raw_dps;
    }
    if (raw_dps < s->bias_min) s->bias_min = raw_dps;
    if (raw_dps > s->bias_max) s->bias_max = raw_dps;
    s->bias_sum += raw_dps;
    s->bias_n++;
    if (now_ms - s->bias_since_ms >= STEER_BIAS_WINDOW_MS) {
        const float mean = s->bias_sum / (float)s->bias_n;
        if (fabsf(mean) <= STEER_BIAS_MAX_DPS) {
            float step = mean - s->bias;
            if (s->have_bias) {
                if (step > STEER_BIAS_STEP_DPS) step = STEER_BIAS_STEP_DPS;
                if (step < -STEER_BIAS_STEP_DPS) step = -STEER_BIAS_STEP_DPS;
            }
            s->bias += step;
            s->have_bias = true;
        }
        s->bias_n = 0;
    }
    s->prev_raw = raw_dps;
    s->last_us = now_us;
    s->have_sample = true;
    s->raw_01dps = to_01(raw_dps);

    logic_update(s, now_ms, touch, steering);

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
                        int64_t now_us, bool touch, bool steering)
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
    steer_angle_step(s, steer_yaw_rate(gyro_rad_s, s->grav), now_us, touch, steering);
}

void steer_angle_set_straight(steer_angle_t* s)
{
    if (s->have_centre) s->centre = s->heading;
    s->angle = 0.0f;
    s->quiet = false;
    s->quiet_lp = s->heading;
    s->out_01deg = 0;
}
