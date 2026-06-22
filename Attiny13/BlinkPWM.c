#define F_CPU 1200000UL //1.2 MHz (9.6 MHz / 8)
#include <avr/io.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <stdint.h>

/* GPIO (PWM output pin) */
#define REG_DIR			DDRB
#define REG_PORT		PORTB
#define BIT_OUT			PB0

/* PWM/Timer registers */
#define REG_CTRL_A		TCCR0A
#define REG_CTRL_B		TCCR0B
#define REG_DUTY		OCR0A

/* Interrupt mask register + bit for Timer0 overflow */
#define REG_INITMASK	TIMSK0
#define BIT_OVF_IE		TOIE0

/* ISR vector name */
#define ISR_OVF_VECTOR	TIM0_OVF_vect

/*Masks
  Fast PWM + NON-INVERTING
*/
#define MASK_MODE		((1 << WGM00) | (1 << WGM01))	//Fast PWM 0..255
#define MASK_OUT_PWM	(1 << COM0A1)					//non-inverting on OC0A
#define MASK_OUT_GPIO	(0)
#define MASK_CLK_BITS	(1 << CS01)

/*Prescaler Value*/
#define PRESCALER_VALUE 8UL

static inline void pwm_tick_init(void)
{
	/* Setting pin as output and set OFF at the start */
	REG_DIR		|= (1 << BIT_OUT);
	REG_PORT	&= ~(1 << BIT_OUT);
	
	/* Timer0: Fast PWM. prescaler /8 */
	REG_CTRL_A = MASK_MODE;
	REG_CTRL_B = MASK_CLK_BITS;
	
	/* At startup 0 */
	REG_DUTY = 0;
	
	/* Overflow interrupt enable */
	REG_INITMASK |= (1 << BIT_OVF_IE);
}

/* brightness: 0..255 (0=OFF, 255=MAX) */
static inline void brightness_set(uint8_t brightness)
{
	if (brightness == 0)
	{
		/* OC0A OFF */
		REG_CTRL_A = MASK_MODE | MASK_OUT_GPIO;
		REG_PORT &= ~(1 << BIT_OUT);
		REG_DUTY = 0;
	}
	else
	{
		/* PWM active */
		REG_CTRL_A = MASK_MODE | MASK_OUT_PWM;
		REG_DUTY = brightness;
	}
}

/* --- Blink engine (tick = Timer0 overflow) --- */
static volatile uint32_t ovf_count = 0;
static volatile uint32_t on_ovf = 0, off_ovf = 0;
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

void blink_set_ms(uint8_t brightness, uint16_t on_ms, uint16_t off_ms)
{
	cli();
	bright_on = brightness;
	on_ovf    = ms_to_ovf(on_ms);
	off_ovf   = ms_to_ovf(off_ms);
	
	ovf_count = 0;
	state_on  = 0;
	brightness_set(0);  //start with OFF
	sei();
}

ISR(ISR_OVF_VECTOR)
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

int main(void)
{
	pwm_tick_init();
	sei();
	
	blink_set_ms(255,1000,1000);
	
	while (1)
	{
		
	}
}