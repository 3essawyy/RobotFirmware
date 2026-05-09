#include <avr/io.h>
#include <avr/interrupt.h>
#include "config.h"
#include "gpio_driver.h"
#include "timer_driver.h"
#include "usart_driver.h"
#include "encoder.h"
#include "motor_hal.h"
#include "sensor_hal.h"
#include "fsm.h"
#include "comms_app.h"

#if DEBUG_UART
static const char * const s_state_names[] = {
    "IDLE", "FWD", "ALIGN", "TL", "TR", "POST", "LOST", "STOP"
};

static uint32_t s_last_debug_ms = 0;
#endif

static uint8_t s_report_sent = 0;

void setup(void) {
    GPIO_Init();
    Timer0_PWM_Init();
    Timer0_Systick_Init();
    Timer1_PWM_ICP_Init();
    USART_Init();
    Encoder_Init();
    Motor_Init();
    Sensor_Init();
    FSM_Init();

    USART_TransmitString("Robot Ready\r\n");
}

void loop(void) {
    uint16_t dl;
    uint16_t df;
    uint16_t dr;

    if (s_report_sent) {
        return;
    }

    Sensor_ScheduleTick();

    dl = Sensor_GetDistance(SENSOR_LEFT);
    df = Sensor_GetDistance(SENSOR_FRONT);
    dr = Sensor_GetDistance(SENSOR_RIGHT);

#if USB_SENSOR_MONITOR_ONLY
#if DEBUG_UART
    {
        uint32_t now = millis();
        if ((now - s_last_debug_ms) >= DEBUG_INTERVAL_MS) {
            s_last_debug_ms = now;

#if FRONT_SENSOR_ONLY_DIAG
            USART_TransmitString("FRONT ");
            USART_TransmitU16(df);
            USART_TransmitString("\r\n");
#else
            USART_TransmitString("MON L:");
            USART_TransmitU16(dl);

            USART_TransmitString(" F:");
            USART_TransmitU16(df);

            USART_TransmitString(" R:");
            USART_TransmitU16(dr);

            USART_TransmitString("\r\n");
#endif
        }
    }
#endif
    Motor_Stop();
    return;
#endif

    FSM_Update(dl, df, dr);

    if (FSM_IsComplete()) {
        Motor_Stop();
        Comms_SendTurnReport();
        s_report_sent = 1;
        return;
    }

#if DEBUG_UART
    {
        uint32_t now = millis();
        if ((now - s_last_debug_ms) >= DEBUG_INTERVAL_MS) {
            s_last_debug_ms = now;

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
