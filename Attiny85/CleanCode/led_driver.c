#include "config.h"
#include "led_driver.h"

#include <stdint.h>

typedef enum {
	FADE_RAMP_UP =0,
	FADE_HOLD_HIGH,
	FADE_RAMP_DOWN,
	FADE_HOLD_LOW
} fade_phase_t;

volatile mode_t mode = MODE_BLINK;
static volatile fade_phase_t fade_phase = FADE_RAMP_UP;

/* --- FADE engine (two-phase: up -> down) --- */
static volatile uint16_t fade_step_ovf = 0;
static volatile uint16_t fade_cnt = 0;
static volatile uint8_t fade_min = 0;
static volatile uint8_t fade_max = 255;
static volatile uint8_t fade_step = 1;
static volatile uint8_t fade_brightness = 0;

static volatile uint16_t hold_high_ovf = 0;
static volatile uint16_t hold_low_ovf  = 0;
static volatile uint16_t hold_cnt	   = 0;

/* --- Blink engine (tick = Timer0 overflow) --- */
static volatile uint16_t ovf_count = 0;
static volatile uint16_t on_ovf = 0, off_ovf = 0;
static volatile uint8_t bright_on = 0;
static volatile uint8_t state_on = 0; // 0=OFF, 1=ON

/* overflow frequency = F_CPU / (PRESCALER * 256) */
static inline uint32_t ms_to_ovf(uint16_t ms)
{
	const uint32_t ovf_hz = (uint32_t)F_CPU / (PRESCALER_VALUE * 510UL);
	uint32_t ticks = ((uint32_t)ms * ovf_hz + 999UL) / 1000UL;
	if (ticks == 0) ticks = 1;
	return ticks;
}

void pwm_tick_init(void)
{
	/* Setting pin as output and set OFF at the start */
	REG_DIR		|= (1 << BIT_OUT);
	REG_PORT	&= ~(1 << BIT_OUT);
	
	/* Timer0: Phase Correct PWM. prescaler /8 */
	REG_CTRL_A = MASK_MODE | MASK_OUT_PWM;
	REG_CTRL_B = MASK_CLK_BITS;
	
	/* At startup 0 */
	REG_DUTY = 0;
	
	/* Overflow interrupt enable */
	REG_INITMASK |= (1 << BIT_OVF_IE);
}

void blink_set_ms(uint8_t brightness, uint16_t on_ms, uint16_t off_ms)
{
	bright_on = brightness;
	on_ovf    = ms_to_ovf(on_ms);
	off_ovf   = ms_to_ovf(off_ms);
	
	ovf_count = 0;
	state_on  = 0;
	REG_DUTY  = 0;
}

void fade_set(uint8_t min_b, uint8_t max_b, uint8_t step, uint16_t step_ms, uint16_t hold_high_ms, uint16_t hold_low_ms)
{
	fade_min = min_b;
	fade_max = max_b;
	fade_step = (step == 0) ? 1 : step;
	
	fade_step_ovf = ms_to_ovf(step_ms);
	fade_cnt = 0;
	
	hold_high_ovf = (hold_high_ms == 0) ? 1 : ms_to_ovf(hold_high_ms);
	hold_low_ovf  = (hold_low_ms  == 0) ? 1 : ms_to_ovf(hold_low_ms);
	hold_cnt = 0;
	
	fade_brightness = fade_min;
	fade_phase = FADE_HOLD_LOW;
	REG_DUTY = fade_brightness;
	
}

/* brightness: 0..255 (0=OFF, 255=MAX) */
void brightness_set(uint8_t brightness)
{
	REG_DUTY = brightness;
}

static void blink_tick(void)
{
	ovf_count++;

	if (state_on)
	{
		if (ovf_count >= on_ovf)
		{
			ovf_count = 0;
			state_on = 0;
			brightness_set(0);
		}
	}
	else
	{
		if (ovf_count >= off_ovf)
		{
			ovf_count = 0;
			state_on = 1;
			brightness_set(bright_on);
		}
	}
}

static void fade_tick(void)
{
	switch (fade_phase)
	{
		case FADE_RAMP_UP:
			fade_cnt++;

			if (fade_cnt < fade_step_ovf)
			return;

			fade_cnt = 0;

			if ((uint16_t)fade_brightness + fade_step >= fade_max)
			{
				fade_brightness = fade_max;
				brightness_set(fade_brightness);

				fade_phase = FADE_HOLD_HIGH;
				hold_cnt = 0;
			}
			else
			{
				fade_brightness += fade_step;
				brightness_set(fade_brightness);
			}
			break;

		case FADE_HOLD_HIGH:
			hold_cnt++;

			if (hold_cnt >= hold_high_ovf)
			{
				hold_cnt = 0;
				fade_phase = FADE_RAMP_DOWN;
			}
			break;

		case FADE_RAMP_DOWN:
			fade_cnt++;

			if (fade_cnt < fade_step_ovf)
			return;

			fade_cnt = 0;

			if (
			(uint16_t)fade_brightness <=
			(uint16_t)fade_min + fade_step
			)
			{
				fade_brightness = fade_min;
				brightness_set(fade_brightness);

				fade_phase = FADE_HOLD_LOW;
				hold_cnt = 0;
			}
			else
			{
				fade_brightness -= fade_step;
				brightness_set(fade_brightness);
			}
			break;

		case FADE_HOLD_LOW:
			hold_cnt++;

			if (hold_cnt >= hold_low_ovf)
			{
				hold_cnt = 0;
				fade_phase = FADE_RAMP_UP;
			}
			break;
	}
}

void led_driver_tick(void)
{
	if (mode == MODE_BLINK)
	{
		blink_tick();
	}
	else if (mode == MODE_FADE)
	{
		fade_tick();
	}
}