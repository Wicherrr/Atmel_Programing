#include "config.h"
#include "led_driver.h"
#include "piezzo_driver.h"
#include <avr/interrupt.h>
#include <stdint.h>

/* ISR vector name */
#define ISR_OVF_VECTOR	TIM0_OVF_vect

/* PB3:
	1 = RUN (switch connected to VCC)
	0 = STOP (pull-down)
*/
static inline uint8_t run_enabled(void)
{
	return (READ_PIN_B & (1 << SW_STOP_IN_B)) ? 1 : 0;
}

/* PB4:
	1 = FADE
	0 = BLINK
*/
static inline uint8_t fade_selected(void)
{
	return (READ_PIN_B & (1 << SW_MOD_IN_B)) ? 1 : 0;
}

static void inputs_init(void)
{
	/* MODE input, external pull-down */
	REG_DIR &= ~(1 << SW_MOD_IN_B);
	REG_PORT &= ~(1 << SW_MOD_IN_B);

	/* STOP input, external pull-down */
	REG_DIR &= ~(1 << SW_STOP_IN_B);
	REG_PORT &= ~(1 << SW_STOP_IN_B);
}

static inline void start_selected_mode(void)
{
	if (fade_selected())
	{
		mode = MODE_FADE;
		fade_set(FADE_MIN_BRIGHTNESS, 
				 FADE_MAX_BRIGHTNESS, 
				 FADE_STEP_VALUE, 
				 FADE_STEP_MS, 
				 FADE_HOLD_HIGH_MS, 
				 FADE_HOLD_LOW_MS);
	}
	else
	{
		mode = MODE_BLINK;
		blink_set_ms(BLINK_BRIGHTNESS, 
					 BLINK_ON_MS, 
					 BLINK_OFF_MS);
	}
}

ISR(TIM0_OVF_vect)
{
	if (mode == MODE_STOP)
	{
		REG_DUTY = 255;

		if (run_enabled())
		{
			start_selected_mode();
		}

		return;
	}

	led_driver_tick();

	/* STOP only at maximum brightness */
	if ((REG_DUTY == 255) && !run_enabled())
	{
		mode = MODE_STOP;
		REG_DUTY = 255;
		return;
	}

	/* Change mode only when LED is OFF */
	if (REG_DUTY == 0)
	{
		if (fade_selected())
		{
			if (mode != MODE_FADE)
			{
				start_selected_mode();
			}
		}
		else
		{
			if (mode != MODE_BLINK)
			{
				start_selected_mode();
			}
		}
	}

}

int main(void)
{
	inputs_init();
	
	piezzo_init();
	piezzo_startup_sound();
	
	pwm_tick_init();
	
	if (run_enabled())
	{
		start_selected_mode();
	}
	else
	{
		mode = MODE_STOP;
		REG_DUTY = 255;
	}
	
	sei();
	
	while (1)
	{
		
	}
}