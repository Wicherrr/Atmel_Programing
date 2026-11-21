#ifndef CONFIG_H
#define CONFIG_H

#define F_CPU 1200000UL //1.2 MHz (9.6 MHz / 8)

#include <avr/io.h>

/* Piezo buzzer - physical pin 6 = PB1 / OC0B */
#define PIEZZO_OUT_B PB1

/* GPIO (PWM output pin) */
#define REG_DIR			DDRB
#define REG_PORT		PORTB
#define BIT_OUT			PB0
#define READ_PIN_B		PINB
#define SW_MOD_IN_B		PB4
#define SW_STOP_IN_B	PB3

/* PWM/Timer registers */
#define REG_CTRL_A		TCCR0A
#define REG_CTRL_B		TCCR0B
#define REG_DUTY		OCR0A

/* Interrupt mask register + bit for Timer0 overflow */
#define REG_INITMASK	TIMSK
#define BIT_OVF_IE		TOIE0

/*Masks
  Phase Correct PWM + NON-INVERTING
*/
#define MASK_MODE		(1 << WGM00)					//Phase Correct PWM
#define MASK_OUT_PWM	(1 << COM0A1)					//non-inverting on OC0A
#define MASK_CLK_BITS	(1 << CS01)

/*Prescaler Value*/
#define PRESCALER_VALUE 8UL

/*Default Blink Settings */
#define BLINK_BRIGHTNESS 255
#define BLINK_ON_MS 1000
#define BLINK_OFF_MS 1000

/*Default Fade Settings */
#define FADE_MIN_BRIGHTNESS 0
#define FADE_MAX_BRIGHTNESS 255
#define FADE_STEP_VALUE 1
#define FADE_STEP_MS 10
#define FADE_HOLD_HIGH_MS 100
#define FADE_HOLD_LOW_MS 100

#endif