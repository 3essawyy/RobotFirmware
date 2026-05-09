/*******************************************************************************
 * gpio_driver.h — GPIO initialization for motor direction, sensor, and button
 *
 * MCAL Layer | ATmega328P bare-metal
 ******************************************************************************/
#ifndef GPIO_DRIVER_H_
#define GPIO_DRIVER_H_

#include <avr/io.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Configure DDR for all GPIO-controlled pins:
 *        - Motor direction: IN1 (PD7), IN2 (PD6), IN3 (PB2), IN4 (PB3)
 *        - Sensor TRIG:     Left (PB4), Front (PB5), Right (PC0)
 *        - Sensor ECHO:     ICP1 (PB0) — input
 *        - Start button:    A1 (PC1) — input with internal pull-up
 *
 * NOTE: PWM output pins (PD5/OC0B, PB1/OC1A) are configured by timer_driver,
 *       not here. USART pins (PD0/RXD, PD1/TXD) are configured by usart_driver.
 */
void GPIO_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* GPIO_DRIVER_H_ */
