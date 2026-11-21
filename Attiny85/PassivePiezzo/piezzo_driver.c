#include "config.h"
#include "piezzo_driver.h"
#include <util/delay.h>

static void piezzo_set_pwm(uint8_t top, uint8_t prescaler)
{
    /* TOP determines PWM frequency */
    OCR0A = top;

    /* Approximately 50% duty cycle */
    OCR0B = top / 2;

    /*
     * Fast PWM
     * TOP = OCR0A
     *
     * WGM02:0 = 111
     *
     * OC0B non-inverting
     */
    TCCR0A =
        (1 << WGM00) |
        (1 << WGM01) |
        (1 << COM0B1);

    /*
     * WGM02 = 1
     * + selected clock prescaler
     */
    TCCR0B =
        (1 << WGM02) |
        prescaler;
}

void piezzo_init(void)
{
	/* PB1 / OC0B output */
	REG_DIR |= (1 << PIEZZO_OUT_B);
}

void piezzo_startup_sound(void)
{
    /*
     * Eb4
     * target: 311.13 Hz
     * actual: ~312.50 Hz
     */
    piezzo_set_pwm(
        59,
        (1 << CS01) | (1 << CS00)
    );

    _delay_ms(1000);


    /*
     * C4
     * target: 261.63 Hz
     * actual: ~260.42 Hz
     */
    piezzo_set_pwm(
        71,
        (1 << CS01) | (1 << CS00)
    );

    _delay_ms(1000);


    /*
     * G4
     * target: 392.00 Hz
     * actual: ~390.63 Hz
     */
    piezzo_set_pwm(
        47,
        (1 << CS01) | (1 << CS00)
    );

    _delay_ms(1000);


    /* Stop Timer0 */
    TCCR0B = 0;

    /* Disconnect OC0B */
    TCCR0A = 0;

    /* Buzzer OFF */
    REG_PORT &= ~(1 << PIEZZO_OUT_B);
}