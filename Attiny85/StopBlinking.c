#define F_CPU 1200000UL //1.2 MHz (9.6 MHz / 8)
#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <stdint.h>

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

/* ISR vector name */
#define ISR_OVF_VECTOR	TIM0_OVF_vect

/*Masks
  Phase Correct PWM + NON-INVERTING
*/
#define MASK_MODE		(1 << WGM00)					//Phase Correct PWM
#define MASK_OUT_PWM	(1 << COM0A1)					//non-inverting on OC0A
#define MASK_CLK_BITS	(1 << CS01)

/*Prescaler Value*/
#define PRESCALER_VALUE 8UL

typedef enum {
	MODE_BLINK = 0,
	MODE_FADE  = 1,
	MODE_STOP  = 2,
} mode_t;

typedef enum {
	FADE_RAMP_UP =0,
	FADE_HOLD_HIGH,
	FADE_RAMP_DOWN,
	FADE_HOLD_LOW
} fade_phase_t;

static volatile mode_t mode = MODE_BLINK;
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
	const uint32_t ovf_hz = (uint32_t)F_CPU / (PRESCALER_VALUE * 256UL);
	uint32_t ticks = ((uint32_t)ms * ovf_hz + 999UL) / 1000UL;
	if (ticks == 0) ticks = 1;
	return ticks;
}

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

static inline void pwm_tick_init(void)
{
	/* Setting pin as output and set OFF at the start */
	REG_DIR		|= (1 << BIT_OUT);
	REG_PORT	&= ~(1 << BIT_OUT);
	
	/* switch input, no internal pull-up */
	REG_DIR		&= ~(1 << SW_MOD_IN_B);
	REG_PORT	&= ~(1 << SW_MOD_IN_B);
	
	/* stop input PB3, no inteernal pull-up */
	REG_DIR		&= ~(1 << SW_STOP_IN_B);
	REG_PORT	&= ~(1 << SW_STOP_IN_B);
	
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

static inline void start_selected_mode(void)
{
	if (fade_selected())
	{
		mode = MODE_FADE;
		fade_set(0, 255, 1, 10, 100, 100);
	}
	else
	{
		mode = MODE_BLINK;
		blink_set_ms(255, 1000, 1000);
	}
}

/* brightness: 0..255 (0=OFF, 255=MAX) */
static inline void brightness_set(uint8_t brightness)
{
	REG_DUTY = brightness;
	
	/* enter STOP only when LED is at maximum brightness */
	if ((brightness == 255) && !run_enabled())
	{
		mode = MODE_STOP;
		REG_DUTY = 255;
		return;
	}
	
	/* mode switching only when LED is fully OFF */
	if (brightness == 0)
	{
		if (fade_selected())
		{
			if (mode != MODE_FADE)
			{
				mode = MODE_FADE;
				fade_set(0, 255, 1, 10, 100, 100);
			}
		}
		else
		{
			if (mode != MODE_BLINK)
			{
				mode = MODE_BLINK;
				blink_set_ms(255, 1000, 1000);
			}
		}
	}
}

ISR(ISR_OVF_VECTOR)
{
	if (mode == MODE_STOP)
	{
		/* hold LED at full brightness during STOP */
		REG_DUTY = 255;
		
		/* leave STOP when PB3 goes back to RUN */
		if (run_enabled())
		{
			start_selected_mode();
		}
		return;
	}
	
	if (mode == MODE_BLINK)
	{
		ovf_count++;
	
		if (state_on)
		{
			if (ovf_count >= on_ovf)
			{
				ovf_count = 0;
				state_on  = 0;
				brightness_set(0);
			}
		}
		else
		{
			if (ovf_count >= off_ovf)
			{
				ovf_count = 0;
				state_on  = 1;
				brightness_set(bright_on);
			}
		}
	}
	else /* MODE_FADE*/
	{
		fade_cnt++;
		if (fade_cnt < fade_step_ovf) return;
		fade_cnt = 0;
		
		switch (fade_phase)
		{
			/* increase */
			case FADE_RAMP_UP:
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
				/* during HOLD_HIGH keep checking STOP condition */
				brightness_set(fade_brightness);
				if (mode == MODE_STOP) return;
				
				if (hold_cnt >= hold_high_ovf)
				{
					hold_cnt = 0;
					fade_phase = FADE_RAMP_DOWN;
				}
				break;
			
			case FADE_RAMP_DOWN:
				if (fade_brightness <= (uint8_t)(fade_min+fade_step))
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
			
			default:
			fade_phase = FADE_RAMP_UP;
			break;
		}
	}
}

int main(void)
{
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