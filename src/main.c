/*******************************************************************************
 * main.c — Entry point for wall-following robot firmware
 *
 * MCU: ATmega328P (Arduino UNO R3) | Bare-Metal C | PlatformIO
 * CMPS445 — Embedded Systems
 *
 * ALL Arduino APIs ARE STRICTLY FORBIDDEN.
 * Every peripheral is configured at the register level.
 *
 * Super-loop architecture:
 *   1. Non-blocking sensor scheduling tick
 *   2. Read latest sensor results
 *   3. FSM update (transitions + motor control)
 *   4. Debug UART output (if enabled)
 *   5. Check completion
 ******************************************************************************/
#include <avr/io.h>
#include <avr/interrupt.h>
#include "config.h"
#include "mcal/gpio_driver.h"
#include "mcal/timer_driver.h"
#include "mcal/usart_driver.h"
#include "mcal/encoder.h"
#include "hal/motor_hal.h"
#include "hal/sensor_hal.h"
#include "app/fsm.h"
#include "app/comms_app.h"

/* ---- Debug: FSM state names ---- */
#if DEBUG_UART
static const char * const s_state_names[] = {
    "IDLE", "FWD", "ALIGN", "TL", "TR", "POST", "LOST", "STOP"
};
#endif

int main(void) {
    /* ================================================================
       Initialization — order matters (dependencies flow downward)
       ================================================================ */
    GPIO_Init();                    /* Motor direction, sensor, button pins  */
    Timer0_PWM_Init();              /* Left motor PWM on OC0B               */
    Timer0_Systick_Init();          /* Millisecond counter via OVF ISR      */
    Timer1_PWM_ICP_Init();          /* Right motor PWM + sensor ICP1        */
    USART_Init();                   /* HC-05 Bluetooth @ 9600 baud          */
    Encoder_Init();                 /* INT0/INT1 — calls sei() internally   */
    Motor_Init();                   /* Ensure motors stopped at startup     */
    Sensor_Init();                  /* Reset sensor scheduler state         */
    FSM_Init();                     /* FSM → IDLE, clear turn log           */

    USART_TransmitString("Robot Ready\r\n");

#if DEBUG_UART
    uint32_t last_debug_ms = 0;
#endif

    /* ================================================================
       Super Loop
       ================================================================ */
    while (1) {
        /* 1. Non-blocking sensor scheduling tick */
        Sensor_ScheduleTick();

        /* 2. Read latest sensor results */
        uint16_t dl = Sensor_GetDistance(SENSOR_LEFT);
        uint16_t df = Sensor_GetDistance(SENSOR_FRONT);
        uint16_t dr = Sensor_GetDistance(SENSOR_RIGHT);

        /* 3. FSM update */
        FSM_Update(dl, df, dr);

        /* 4. Check completion before any optional telemetry */
        if (FSM_IsComplete()) {
            Motor_Stop();
            Comms_SendTurnReport();
            break;
        }

        /* 5. Debug output (if enabled) */
#if DEBUG_UART
        {
            uint32_t now = millis();
            if ((now - last_debug_ms) >= DEBUG_INTERVAL_MS) {
                last_debug_ms = now;

                USART_TransmitString("S:");
                USART_TransmitString(s_state_names[FSM_GetState()]);

                USART_TransmitString(" L:");
                USART_TransmitU16(dl);

                USART_TransmitString(" F:");
                USART_TransmitU16(df);

                USART_TransmitString(" R:");
                USART_TransmitU16(dr);

                USART_TransmitString(" T:");
                USART_TransmitU16(g_turn_count);

                USART_TransmitString("\r\n");
            }
        }
#endif
    }

    /* Idle forever after completion */
    while (1) {
        /* Low-power idle could go here */
    }

    return 0;
}
