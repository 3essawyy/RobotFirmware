/*******************************************************************************
 * motor_hal.c — Motor control abstraction (direction + speed + balance trim)
 *
 * HAL Layer | ATmega328P bare-metal
 *
 * Direction encoding (L298N):
 *   Motor A (Left):  Forward = IN1=1,IN2=0 | Reverse = IN1=0,IN2=1 | Stop = 0,0
 *   Motor B (Right): Forward = IN3=1,IN4=0 | Reverse = IN3=0,IN4=1 | Stop = 0,0
 ******************************************************************************/
#include <avr/io.h>
#include "motor_hal.h"
#include "config.h"
#include "mcal/timer_driver.h"

void Motor_Init(void) {
    /* Direction pins are already configured as outputs by GPIO_Init().
     * Ensure motors start stopped. */
    Motor_Stop();
}

void Motor_Forward(void) {
    /* Left motor forward: IN1=HIGH, IN2=LOW */
    LEFT_IN1_PORT |=  (1 << LEFT_IN1_PIN);
    LEFT_IN2_PORT &= ~(1 << LEFT_IN2_PIN);

    /* Right motor forward: IN3=HIGH, IN4=LOW */
    RIGHT_IN3_PORT |=  (1 << RIGHT_IN3_PIN);
    RIGHT_IN4_PORT &= ~(1 << RIGHT_IN4_PIN);
}

void Motor_TurnLeft(void) {
    /* Left motor REVERSE: IN1=LOW, IN2=HIGH */
    LEFT_IN1_PORT &= ~(1 << LEFT_IN1_PIN);
    LEFT_IN2_PORT |=  (1 << LEFT_IN2_PIN);

    /* Right motor FORWARD: IN3=HIGH, IN4=LOW */
    RIGHT_IN3_PORT |=  (1 << RIGHT_IN3_PIN);
    RIGHT_IN4_PORT &= ~(1 << RIGHT_IN4_PIN);
}

void Motor_TurnRight(void) {
    /* Left motor FORWARD: IN1=HIGH, IN2=LOW */
    LEFT_IN1_PORT |=  (1 << LEFT_IN1_PIN);
    LEFT_IN2_PORT &= ~(1 << LEFT_IN2_PIN);

    /* Right motor REVERSE: IN3=LOW, IN4=HIGH */
    RIGHT_IN3_PORT &= ~(1 << RIGHT_IN3_PIN);
    RIGHT_IN4_PORT |=  (1 << RIGHT_IN4_PIN);
}

void Motor_Stop(void) {
    /* All direction pins LOW */
    LEFT_IN1_PORT  &= ~(1 << LEFT_IN1_PIN);
    LEFT_IN2_PORT  &= ~(1 << LEFT_IN2_PIN);
    RIGHT_IN3_PORT &= ~(1 << RIGHT_IN3_PIN);
    RIGHT_IN4_PORT &= ~(1 << RIGHT_IN4_PIN);

    /* PWM duty = 0 */
    Motor_SetLeftSpeed(0);
    Motor_SetRightSpeed(0);
}

void Motor_SetSpeed(uint8_t left_pwm, uint8_t right_pwm) {
    /* Apply balance trim */
    int16_t l = (int16_t)left_pwm  - LEFT_TRIM;
    int16_t r = (int16_t)right_pwm + RIGHT_TRIM;

    /* Clamp to 0–255 */
    if (l < 0)   l = 0;
    if (l > 255) l = 255;
    if (r < 0)   r = 0;
    if (r > 255) r = 255;

    Motor_SetLeftSpeed((uint8_t)l);
    Motor_SetRightSpeed((uint8_t)r);
}
