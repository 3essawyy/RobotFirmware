/*******************************************************************************
 * usart_driver.c — USART0 driver for HC-05 Bluetooth communication
 *
 * MCAL Layer | ATmega328P bare-metal
 * 9600 baud, 8N1 | TX = PD1, RX = PD0
 *
 * HC-05 wiring:
 *   MCU TX (PD1) → 1kΩ → HC-05 RX → 2kΩ → GND  (voltage divider: 5V → 3.3V)
 *   HC-05 TX → PD0/MCU RX direct                 (3.3V is valid HIGH for 5V AVR)
 ******************************************************************************/
#include <avr/io.h>
#include <stdlib.h>
#include "usart_driver.h"
#include "config.h"

void USART_Init(void) {
    /* Set baud rate — UBRR_VALUE = 103 for 9600 baud at 16 MHz */
    UBRR0H = (uint8_t)(UBRR_VALUE >> 8);
    UBRR0L = (uint8_t)(UBRR_VALUE & 0xFF);

    /* Enable transmitter and receiver */
    UCSR0B = (1 << TXEN0) | (1 << RXEN0);

    /* Frame format: 8 data bits, 1 stop bit, no parity */
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}

void USART_Transmit(uint8_t data) {
    /* Wait for transmit buffer to be empty */
    while (!(UCSR0A & (1 << UDRE0)))
        ;
    UDR0 = data;
}

uint8_t USART_Receive(void) {
    /* Wait for data to be received */
    while (!(UCSR0A & (1 << RXC0)))
        ;
    return UDR0;
}

void USART_TransmitString(const char *str) {
    while (*str) {
        USART_Transmit((uint8_t)*str);
        str++;
    }
}

void USART_TransmitU16(uint16_t val) {
    char buf[6];                  /* Max "65535" + null = 6 chars */
    utoa(val, buf, 10);           /* avr-libc unsigned int to ASCII */
    USART_TransmitString(buf);
}
