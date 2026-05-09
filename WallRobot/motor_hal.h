/*******************************************************************************
 * motor_hal.h — Motor control abstraction (direction + speed + balance trim)
 *
 * HAL Layer | ATmega328P bare-metal
 *
 * Left motor:  ENA = OC0B (PD5), IN1 = PD7, IN2 = PD6
 * Right motor: ENB = OC1A (PB1), IN3 = PB2, IN4 = PB3
 ******************************************************************************/
#ifndef MOTOR_HAL_H_
#define MOTOR_HAL_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize motor GPIO (direction pins already set by GPIO_Init).
 *        Ensures motors start in stopped state.
 */
void Motor_Init(void);

/**
 * @brief Set both motors to forward direction.
 *        Left:  IN1=HIGH, IN2=LOW
 *        Right: IN3=HIGH, IN4=LOW
 */
void Motor_Forward(void);

/**
 * @brief Pivot left in place.
 *        Left=REVERSE (IN1=LOW, IN2=HIGH), Right=FORWARD (IN3=HIGH, IN4=LOW)
 */
void Motor_TurnLeft(void);

/**
 * @brief Pivot right in place.
 *        Left=FORWARD (IN1=HIGH, IN2=LOW), Right=REVERSE (IN3=LOW, IN4=HIGH)
 */
void Motor_TurnRight(void);

/**
 * @brief Stop both motors — direction pins LOW, PWM duty = 0.
 */
void Motor_Stop(void);

/**
 * @brief Set motor speeds with balance trim applied internally.
 *        effective_left  = clamp(left_pwm  - LEFT_TRIM,  0, 255)
 *        effective_right = clamp(right_pwm + RIGHT_TRIM, 0, 255)
 * @param left_pwm   Raw left motor duty cycle (0–255).
 * @param right_pwm  Raw right motor duty cycle (0–255).
 */
void Motor_SetSpeed(uint8_t left_pwm, uint8_t right_pwm);

#ifdef __cplusplus
}
#endif

#endif /* MOTOR_HAL_H_ */
