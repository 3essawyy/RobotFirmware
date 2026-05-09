/*******************************************************************************
 * timer_driver.c — Timer0 (Left PWM + Systick) and Timer1 (Right PWM + ICP)
 *
 * MCAL Layer | ATmega328P bare-metal
 ******************************************************************************/
#include <avr/io.h>
#include <avr/interrupt.h>
#include "timer_driver.h"

/* ---- Systick counter (ISR-shared, must be volatile) ---- */
static volatile uint32_t _millis_count = 0;

/* ========================================================================== */
/*  Timer0 — Left Motor PWM on OC0B (PD5)                                    */
/* ========================================================================== */
void Timer0_PWM_Init(void) {
    /* Set PD5 (OC0B) as output for PWM */
    DDRD |= (1 << PD5);

    /*
     * Fast PWM mode (WGM00=1, WGM01=1, WGM02=0)
     * Non-inverting on OC0B: COM0B1=1, COM0B0=0
     * OC0A disconnected (used only for systick overflow, no pin output)
     */
    TCCR0A = (1 << COM0B1) | (1 << WGM01) | (1 << WGM00);

    /* Prescaler /64 → PWM freq = 16 MHz / (64 × 256) ≈ 977 Hz */
    TCCR0B = (1 << CS01) | (1 << CS00);

    /* Start with motor stopped */
    OCR0B = 0;
}

/* ========================================================================== */
/*  Timer0 OVF ISR — Millisecond Systick                                      */
/* ========================================================================== */
void Timer0_Systick_Init(void) {
    /* Enable Timer0 overflow interrupt */
    TIMSK0 |= (1 << TOIE0);
    /* Note: Timer0 is already running from Timer0_PWM_Init().
     * Each overflow period = 256 × 64 / 16 MHz = 1.024 ms. */
}

ISR(TIMER0_OVF_vect) {
    _millis_count++;
}

uint32_t millis(void) {
    uint32_t ms;
    uint8_t sreg = SREG;      /* Save interrupt state */
    cli();                     /* Disable interrupts for atomic 32-bit read */
    ms = _millis_count;
    SREG = sreg;               /* Restore interrupt state */
    return ms;
}

/* ========================================================================== */
/*  Timer1 — Right Motor PWM on OC1A (PB1) + ICP1 echo capture (PB0)         */
/* ========================================================================== */
void Timer1_PWM_ICP_Init(void) {
    /* Set PB1 (OC1A) as output for PWM */
    DDRB |= (1 << PB1);
    /* PB0 (ICP1) is input — already set by GPIO_Init() */

    /*
     * Fast PWM 8-bit: WGM10=1, WGM12=1 (TOP=0xFF)
     * Non-inverting on OC1A: COM1A1=1, COM1A0=0
     */
    TCCR1A = (1 << COM1A1) | (1 << WGM10);

    /*
     * WGM12=1 (part of Fast PWM 8-bit mode)
     * Prescaler /8 → tick = 0.5 µs
     * ICES1=1 → start capturing on rising edge
     */
    TCCR1B = (1 << WGM12) | (1 << ICES1) | (1 << CS11);

    /* Enable Input Capture and overflow interrupts */
    TIMSK1 |= (1 << ICIE1) | (1 << TOIE1);

    /* Clear any pending capture/overflow flags */
    TIFR1 |= (1 << ICF1) | (1 << TOV1);

    /* Start with motor stopped */
    OCR1A = 0;
}

/* ---- PWM speed setters ---- */

void Motor_SetLeftSpeed(uint8_t s) {
    OCR0B = s;
}

void Motor_SetRightSpeed(uint8_t s) {
    /* In 8-bit Fast PWM mode, only the low byte matters.
     * OCR1A is 16-bit register; write via OCR1A (compiler handles H/L). */
    OCR1A = s;
}
