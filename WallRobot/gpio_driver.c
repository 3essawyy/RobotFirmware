/*******************************************************************************
 * gpio_driver.c — GPIO initialization for motor direction, sensor, and button
 *
 * MCAL Layer | ATmega328P bare-metal
 ******************************************************************************/
#include "gpio_driver.h"
#include "config.h"

void GPIO_Init(void) {
    /* ---- Motor direction pins — all OUTPUT ---- */
    LEFT_IN1_DDR  |= (1 << LEFT_IN1_PIN);    /* PD7 — IN1 */
    LEFT_IN2_DDR  |= (1 << LEFT_IN2_PIN);    /* PD6 — IN2 */
    RIGHT_IN3_DDR |= (1 << RIGHT_IN3_PIN);   /* PB2 — IN3 */
    RIGHT_IN4_DDR |= (1 << RIGHT_IN4_PIN);   /* PB3 — IN4 */

    /* ---- Sensor TRIG pins — all OUTPUT, start LOW ---- */
    TRIG_LEFT_DDR  |= (1 << TRIG_LEFT_PIN);  /* PB4 — Left TRIG  */
    TRIG_FRONT_DDR |= (1 << TRIG_FRONT_PIN); /* PB5 — Front TRIG */
    TRIG_RIGHT_DDR |= (1 << TRIG_RIGHT_PIN); /* PC0 — Right TRIG */

    TRIG_LEFT_PORT  &= ~(1 << TRIG_LEFT_PIN);
    TRIG_FRONT_PORT &= ~(1 << TRIG_FRONT_PIN);
    TRIG_RIGHT_PORT &= ~(1 << TRIG_RIGHT_PIN);

    /* ---- Sensor ECHO bus — INPUT (ICP1 = PB0) ---- */
    ECHO_LEFT_DDR  &= ~(1 << ECHO_LEFT_PIN);
    ECHO_FRONT_DDR &= ~(1 << ECHO_FRONT_PIN);
    ECHO_RIGHT_DDR &= ~(1 << ECHO_RIGHT_PIN);

    /* ---- Start button — INPUT with internal pull-up ---- */
    BTN_DDR  &= ~(1 << BTN_PIN);             /* PC1 — input */
    BTN_PORT |=  (1 << BTN_PIN);              /* Enable pull-up */
}
