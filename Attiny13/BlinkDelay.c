#define F_CPU 1200000UL   // 1.2 MHz (9.6 MHz / 8)
#include <avr/io.h>
#include <util/delay.h>

int main(void)
{
	// PB0 as output
	DDRB |= (1 << PB0);

	while (1)
	{
		// LED ON
		PORTB |= (1 << PB0);
		_delay_ms(2000);

		// LED OFF
		PORTB &= ~(1 << PB0);
		_delay_ms(500);
	}
}