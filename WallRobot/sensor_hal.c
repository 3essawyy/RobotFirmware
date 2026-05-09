/*******************************************************************************
 * sensor_hal.c - 3x HC-SR04 ultrasonic sensor management
 *
 * Left ECHO  -> D8  / PB0 / ICP1
 * Front ECHO -> A2  / PC2 / PCINT10
 * Right ECHO -> A3  / PC3 / PCINT11
 *
 * Sensors are still triggered one at a time in 25 ms slots. Timer1 is used as
 * the shared timestamp source for all echo pulse measurements.
 ******************************************************************************/
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>
#include "sensor_hal.h"
#include "config.h"
#include "timer_driver.h"

typedef enum {
    SS_IDLE,
    SS_TRIG_LEFT,   SS_WAIT_LEFT,
    SS_TRIG_FRONT,  SS_WAIT_FRONT,
    SS_TRIG_RIGHT,  SS_WAIT_RIGHT
} SensorScheduleState_t;

static volatile uint16_t g_echo_rise = 0;
static volatile uint16_t g_raw_distance[3] = {SENSOR_OOR_CM, SENSOR_OOR_CM, SENSOR_OOR_CM};
static volatile uint8_t  g_capture_done = 0;
static volatile uint8_t  g_active_sensor = 0;
static volatile uint32_t g_timer1_overflows = 0;
static volatile uint32_t g_echo_rise_ticks = 0;
static volatile uint8_t  g_waiting_for_falling = 0;

static SensorScheduleState_t s_state = SS_IDLE;
static uint32_t s_slot_start_ms = 0;

#if USB_SENSOR_MONITOR_ONLY
#define TIMER1_OVERFLOW_SHIFT 16U
#define TIMER1_CAPTURE_LOW_HALF 32768U
#else
#define TIMER1_OVERFLOW_SHIFT 8U
#define TIMER1_CAPTURE_LOW_HALF 128U
#endif

static inline void trig_pulse_10us(volatile uint8_t *port, uint8_t pin) {
    *port |=  (1 << pin);
    _delay_us(10);
    *port &= ~(1 << pin);
}

static uint32_t timer1_extended_ticks(uint16_t captured) {
    uint32_t overflows = g_timer1_overflows;

    if ((TIFR1 & (1 << TOV1)) && (captured < TIMER1_CAPTURE_LOW_HALF)) {
        overflows++;
    }

    return (overflows << TIMER1_OVERFLOW_SHIFT) + captured;
}

static void echo_edge_captured(uint8_t level_high, uint16_t captured) {
    uint32_t now_ticks = timer1_extended_ticks(captured);

    if (level_high && !g_waiting_for_falling) {
        g_echo_rise = captured;
        g_echo_rise_ticks = now_ticks;
        g_waiting_for_falling = 1;
        return;
    }

    if (!level_high && g_waiting_for_falling) {
        uint32_t echo_ticks = now_ticks - g_echo_rise_ticks;

        if (echo_ticks > (uint32_t)(SENSOR_OOR_CM * 116UL)) {
            g_raw_distance[g_active_sensor] = SENSOR_OOR_CM;
        } else {
            g_raw_distance[g_active_sensor] = (uint16_t)(echo_ticks / 116UL);
        }

        g_capture_done = 1;
        g_waiting_for_falling = 0;
    }
}

static void capture_prepare(uint8_t sensor_id) {
    g_capture_done = 0;
    g_waiting_for_falling = 0;

    if (sensor_id == SENSOR_LEFT) {
        /* Left uses ICP1 — enable capture IRQ, disable PCINT echo pins */
        PCMSK1 &= ~((1 << PCINT10) | (1 << PCINT11));
        TCCR1B |= (1 << ICES1);            /* next edge = rising          */
        TIFR1  |= (1 << ICF1) | (1 << TOV1);
        TIMSK1 |= (1 << ICIE1);            /* enable ICP1 interrupt        */
    } else {
        /* Front/Right use PCINT — disable ICP1 capture IRQ */
        TIMSK1 &= ~(1 << ICIE1);
        TIFR1  |= (1 << ICF1);             /* clear stale ICP flag         */

        /* Enable ONLY the pin-change bit for the active echo pin */
        if (sensor_id == SENSOR_FRONT) {
            PCMSK1 = (PCMSK1 & ~(1 << PCINT11)) | (1 << PCINT10);
        } else {  /* SENSOR_RIGHT */
            PCMSK1 = (PCMSK1 & ~(1 << PCINT10)) | (1 << PCINT11);
        }
        PCIFR |= (1 << PCIF1);             /* clear stale PCINT flag       */
    }
}

static uint8_t slot_complete(uint32_t now, uint8_t sensor_id, SensorScheduleState_t next_state) {
    uint32_t elapsed = now - s_slot_start_ms;

    if (!g_capture_done && elapsed >= SENSOR_TIMEOUT_MS) {
        g_raw_distance[sensor_id] = SENSOR_OOR_CM;
        g_capture_done = 1;
    }

    if (g_capture_done && elapsed >= SENSOR_CYCLE_MS) {
        s_state = next_state;
        return 1;
    }

    return 0;
}

ISR(TIMER1_OVF_vect) {
    g_timer1_overflows++;
}

ISR(TIMER1_CAPT_vect) {
    uint16_t captured = ICR1;

    if (g_active_sensor != SENSOR_LEFT) {
        TIFR1 |= (1 << ICF1);
        return;
    }

    if (TCCR1B & (1 << ICES1)) {
        echo_edge_captured(1, captured);
        TCCR1B &= ~(1 << ICES1);
    } else {
        echo_edge_captured(0, captured);
        TIFR1 |= (1 << ICF1);
    }
}

ISR(PCINT1_vect) {
    uint8_t front_high = (ECHO_FRONT_PIN_REG & (1 << ECHO_FRONT_PIN)) ? 1 : 0;
    uint8_t right_high = (ECHO_RIGHT_PIN_REG & (1 << ECHO_RIGHT_PIN)) ? 1 : 0;
    uint16_t captured = TCNT1;

    if (g_active_sensor == SENSOR_FRONT) {
        echo_edge_captured(front_high, captured);
    } else if (g_active_sensor == SENSOR_RIGHT) {
        echo_edge_captured(right_high, captured);
    }
}

void Sensor_Init(void) {
    s_state = SS_IDLE;
    s_slot_start_ms = 0;
    g_capture_done = 0;
    g_timer1_overflows = 0;
    g_echo_rise_ticks = 0;
    g_waiting_for_falling = 0;

    /* PCMSK1 bits are set per-slot in capture_prepare() */
    PCMSK1 &= ~((1 << PCINT10) | (1 << PCINT11));
    PCIFR  |= (1 << PCIF1);
    PCICR  |= (1 << PCIE1);

    for (uint8_t i = 0; i < 3; i++) {
        g_raw_distance[i] = SENSOR_OOR_CM;
    }
}

void Sensor_ScheduleTick(void) {
    uint32_t now = millis();

    switch (s_state) {
    case SS_IDLE:
#if FRONT_SENSOR_ONLY_DIAG
        s_state = SS_TRIG_FRONT;
#else
        s_state = SS_TRIG_LEFT;
#endif
        /* fall through */

    case SS_TRIG_LEFT:
        g_active_sensor = SENSOR_LEFT;
        capture_prepare(SENSOR_LEFT);
        trig_pulse_10us(&TRIG_LEFT_PORT, TRIG_LEFT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_LEFT;
        break;

    case SS_WAIT_LEFT:
        (void)slot_complete(now, SENSOR_LEFT, SS_TRIG_FRONT);
        break;

    case SS_TRIG_FRONT:
        g_active_sensor = SENSOR_FRONT;
        capture_prepare(SENSOR_FRONT);
        trig_pulse_10us(&TRIG_FRONT_PORT, TRIG_FRONT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_FRONT;
        break;

    case SS_WAIT_FRONT:
#if FRONT_SENSOR_ONLY_DIAG
        (void)slot_complete(now, SENSOR_FRONT, SS_IDLE);
#else
        (void)slot_complete(now, SENSOR_FRONT, SS_TRIG_RIGHT);
#endif
        break;

    case SS_TRIG_RIGHT:
        g_active_sensor = SENSOR_RIGHT;
        capture_prepare(SENSOR_RIGHT);
        trig_pulse_10us(&TRIG_RIGHT_PORT, TRIG_RIGHT_PIN);
        s_slot_start_ms = now;
        s_state = SS_WAIT_RIGHT;
        break;

    case SS_WAIT_RIGHT:
        (void)slot_complete(now, SENSOR_RIGHT, SS_IDLE);
        break;
    }
}

uint16_t Sensor_GetDistance(SensorID_t id) {
    uint16_t distance;
    uint8_t sreg;

    if (id > SENSOR_RIGHT) return 0;

    sreg = SREG;
    cli();
    distance = g_raw_distance[id];
    SREG = sreg;

    return distance;
}

uint8_t Sensor_IsWall(SensorID_t id) {
    uint16_t d = Sensor_GetDistance(id);
    return (d > 0 && d <= WALL_PRESENT_CM) ? 1 : 0;
}

uint8_t Sensor_IsLost(SensorID_t id) {
    uint16_t d = Sensor_GetDistance(id);
    return (d > WALL_LOST_CM) ? 1 : 0;
}
