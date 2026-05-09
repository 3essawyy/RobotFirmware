/*******************************************************************************
 * usart_driver.h — USART0 driver for HC-05 Bluetooth communication
 *
 * MCAL Layer | ATmega328P bare-metal
 * 9600 baud, 8N1 | TX = PD1, RX = PD0
 ******************************************************************************/
#ifndef USART_DRIVER_H_
#define USART_DRIVER_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize USART0 at 9600 baud, 8-bit, no parity, 1 stop bit.
 */
void USART_Init(void);

/**
 * @brief Transmit a single byte (blocking — polls UDRE0).
 * @param data  Byte to send.
 */
void USART_Transmit(uint8_t data);

/**
 * @brief Receive a single byte (blocking — polls RXC0).
 * @return Received byte.
 */
uint8_t USART_Receive(void);

/**
 * @brief Transmit a null-terminated string.
 * @param str  Pointer to string.
 */
void USART_TransmitString(const char *str);

/**
 * @brief Transmit an unsigned 16-bit integer as a decimal string.
 *        Useful for debug printing sensor distances.
 * @param val  Value to print (0–65535).
 */
void USART_TransmitU16(uint16_t val);

#ifdef __cplusplus
}
#endif

#endif /* USART_DRIVER_H_ */
