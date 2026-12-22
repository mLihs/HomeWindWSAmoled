#ifndef FT3168_H
#define FT3168_H
#include "driver/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif 

void Touch_Init(void);

/* 0: not touched, 1: touched (x, y set), TOUCH_READ_FAILED: the controller did not answer */
#define TOUCH_READ_FAILED 2
uint8_t getTouch(uint16_t *x,uint16_t *y);

// I2C functions used by QMI8658 IMU driver
esp_err_t I2C_writr_buff(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);
esp_err_t I2C_read_buff(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len);

#ifdef __cplusplus
}
#endif
#endif