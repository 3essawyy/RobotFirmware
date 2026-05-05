/*******************************************************************************
 * comms_app.c — Bluetooth turn report communication
 *
 * Application Layer | Wall-Following Robot
 *
 * Formats and transmits the turn log via UART (HC-05 Bluetooth).
 * Uses itoa() from avr-libc <stdlib.h>. No Arduino Serial class.
 ******************************************************************************/
#include <stdlib.h>
#include "comms_app.h"
#include "app/fsm.h"
#include "mcal/usart_driver.h"

void Comms_SendTurnReport(void) {
    char buf[8];

    USART_TransmitString("Turns: ");
    itoa(g_turn_count, buf, 10);
    USART_TransmitString(buf);
    USART_TransmitString("\r\nSequence: ");

    for (uint8_t i = 0; i < g_turn_count; i++) {
        USART_Transmit((uint8_t)g_turn_seq[i]);
        if (i < g_turn_count - 1) {
            USART_TransmitString(", ");
        }
    }

    USART_TransmitString("\r\n");
}
