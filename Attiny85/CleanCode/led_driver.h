#ifndef LED_DRIVER_H
#define LED_DRIVER_H

#include <stdint.h>

typedef enum {
	MODE_BLINK = 0,
	MODE_FADE  = 1,
	MODE_STOP  = 2,
} mode_t;

extern volatile mode_t mode;

void pwm_tick_init(void);
void blink_set_ms(uint8_t brightness, uint16_t on_ms, uint16_t off_ms);
void fade_set(uint8_t min_b, uint8_t max_b, uint8_t step, uint16_t step_ms, uint16_t hold_high_ms, uint16_t hold_low_ms);
void brightness_set(uint8_t brightness);
void led_driver_tick(void);

#endif