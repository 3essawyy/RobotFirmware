/*******************************************************************************
 * encoder.c — Quadrature encoder driver via INT0 / INT1
 *
 * MCAL Layer | ATmega328P bare-metal
 *
 * INT0 (PD2) → Motor A (left)  Channel A — rising edge
 * INT1 (PD3) → Motor B (right) Channel A — rising edge
 ******************************************************************************/
#include <avr/io.h>
#include <avr/interrupt.h>
#include "encoder.h"

/* ---- ISR-shared counters (must be volatile) ---- */
volatile int32_t g_encoderA = 0;    /* Motor A (left) pulse count  */
volatile int32_t g_encoderB = 0;    /* Motor B (right) pulse count */

void Encoder_Init(void) {
    /* PD2 (INT0) and PD3 (INT1) as inputs */
    DDRD &= ~((1 << PD2) | (1 << PD3));

    /* Rising edge trigger for INT0: ISC01=1, ISC00=1 */
    EICRA |= (1 << ISC01) | (1 << ISC00);

    /* Rising edge trigger for INT1: ISC11=1, ISC10=1 */
    EICRA |= (1 << ISC11) | (1 << ISC10);

    /* Enable INT0 and INT1 */
    EIMSK |= (1 << INT0) | (1 << INT1);

    /* Enable global interrupts */
    sei();
}

void Encoder_Reset(void) {
    uint8_t sreg = SREG;
    cli();
    g_encoderA = 0;
    g_encoderB = 0;
    SREG = sreg;
}

int32_t Encoder_GetA(void) {
    int32_t val;
    uint8_t sreg = SREG;
    cli();
    val = g_encoderA;
    SREG = sreg;
    return val;
}

int32_t Encoder_GetB(void) {
    int32_t val;
    uint8_t sreg = SREG;
    cli();
    val = g_encoderB;
    SREG = sreg;
    return val;
}

/* ---- ISRs ---- */
ISR(INT0_vect) {
    g_encoderA++;
}

ISR(INT1_vect) {
    g_encoderB++;
}
