/*******************************************************************************
 * timer_driver.h — Timer0 (Left PWM + Systick) and Timer1 (Right PWM + ICP)
 *
 * MCAL Layer | ATmega328P bare-metal
 *
 * Timer0: OC0B (PD5) = Left motor PWM  |  OVF ISR = millisecond systick
 * Timer1: OC1A (PB1) = Right motor PWM |  ICP1 (PB0) = ultrasonic echo capture
 *
 * Timer0 dual-use note: OC0B output compare and TOIE0 overflow interrupt are
 * independent features of Timer0 — no conflict exists.
 ******************************************************************************/
#ifndef TIMER_DRIVER_H_
#define TIMER_DRIVER_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize Timer0 in Fast PWM mode for left motor speed control.
 *        OC0B = PD5, prescaler /64 → ~977 Hz PWM frequency.
 */
void Timer0_PWM_Init(void);

/**
 * @brief Enable Timer0 overflow interrupt for millisecond systick.
 *        Each overflow ≈ 1.024 ms at 16 MHz / 64 prescaler.
 *        Must be called AFTER Timer0_PWM_Init() (same timer, additive config).
 */
void Timer0_Systick_Init(void);

/**
 * @brief Initialize Timer1 for right motor PWM (OC1A = PB1) and
 *        input capture (ICP1 = PB0) for ultrasonic echo measurement.
 *        Fast PWM 8-bit, prescaler /8 → tick = 0.5 µs.
 */
void Timer1_PWM_ICP_Init(void);

/**
 * @brief Set left motor PWM duty cycle.
 * @param s  Duty cycle 0–255 (writes OCR0B directly).
 */
void Motor_SetLeftSpeed(uint8_t s);

/**
 * @brief Set right motor PWM duty cycle.
 * @param s  Duty cycle 0–255 (writes OCR1AL directly; 8-bit PWM mode).
 */
void Motor_SetRightSpeed(uint8_t s);

/**
 * @brief Non-blocking millisecond counter (replacement for Arduino millis()).
 *        Atomic 32-bit read with SREG save/restore.
 * @return Milliseconds since Timer0_Systick_Init() was called.
 */
uint32_t millis(void);

#ifdef __cplusplus
}
#endif

#endif /* TIMER_DRIVER_H_ */
