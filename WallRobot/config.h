/*******************************************************************************
 * config.h — All compile-time constants, thresholds, tuning parameters
 *
 * Wall-Following Robot | CMPS445 — Embedded Systems
 * MCU: ATmega328P (Arduino UNO R3) | Bare-Metal C
 *
 * RULE: Every tuneable number lives here. Never hardcode magic numbers
 *       in driver or application files.
 ******************************************************************************/
#ifndef CONFIG_H_
#define CONFIG_H_

#ifndef F_CPU
#define F_CPU  16000000UL          /* Must match crystal / resonator          */
#endif

/* ====================================================================
   DEBUG OPTIONS
   ==================================================================== */
#define DEBUG_UART          1      /* 1 = print sensor/FSM data over UART    */
#define DEBUG_INTERVAL_MS   200    /* How often to print debug info (ms)     */
#define USB_SENSOR_MONITOR_ONLY 1  /* 1 = print sensors only, do not drive    */
#define FRONT_SENSOR_ONLY_DIAG 0   /* 1 = trigger only the front sensor       */

/* ====================================================================
   USART
   ==================================================================== */
#define BAUD_RATE       9600UL
#define UBRR_VALUE      ((F_CPU / (16UL * BAUD_RATE)) - 1UL)  /* = 103 */

/* ====================================================================
   MOTOR PWM PINS (bare-metal register names)
   Left motor:  Timer0 OC0B = PD5
   Right motor: Timer1 OC1A = PB1
   ==================================================================== */

/* ---- Motor Direction GPIO ---- */
#define LEFT_IN1_DDR    DDRD
#define LEFT_IN1_PORT   PORTD
#define LEFT_IN1_PIN    PD7

#define LEFT_IN2_DDR    DDRD
#define LEFT_IN2_PORT   PORTD
#define LEFT_IN2_PIN    PD6

#define RIGHT_IN3_DDR   DDRB
#define RIGHT_IN3_PORT  PORTB
#define RIGHT_IN3_PIN   PB2

#define RIGHT_IN4_DDR   DDRB
#define RIGHT_IN4_PORT  PORTB
#define RIGHT_IN4_PIN   PB3

/* ====================================================================
   SENSOR SELECT / TRIG PINS (individual TRIG per sensor)
   ==================================================================== */
#define TRIG_LEFT_DDR   DDRB
#define TRIG_LEFT_PORT  PORTB
#define TRIG_LEFT_PIN   PB4        /* D12 */

#define TRIG_FRONT_DDR  DDRB
#define TRIG_FRONT_PORT PORTB
#define TRIG_FRONT_PIN  PB5        /* D13 */

#define TRIG_RIGHT_DDR  DDRC
#define TRIG_RIGHT_PORT PORTC
#define TRIG_RIGHT_PIN  PC0        /* A0 */

/* ECHO bus — all 3 echo pins tied to ICP1 = PB0 (D8) */
#define ECHO_LEFT_DDR       DDRB
#define ECHO_LEFT_PIN_REG   PINB
#define ECHO_LEFT_PIN       PB0        /* D8 / ICP1 */

#define ECHO_FRONT_DDR      DDRC
#define ECHO_FRONT_PIN_REG  PINC
#define ECHO_FRONT_PIN      PC2        /* A2 / PCINT10 */

#define ECHO_RIGHT_DDR      DDRC
#define ECHO_RIGHT_PIN_REG  PINC
#define ECHO_RIGHT_PIN      PC3        /* A3 / PCINT11 */

#define ECHO_DDR        ECHO_LEFT_DDR
#define ECHO_PIN_REG    ECHO_LEFT_PIN_REG
#define ECHO_PIN        ECHO_LEFT_PIN

/* ====================================================================
   START BUTTON (active LOW, internal pull-up)
   ==================================================================== */
#define BTN_DDR         DDRC
#define BTN_PORT        PORTC
#define BTN_PIN_REG     PINC
#define BTN_PIN         PC1        /* A1 */

/* ====================================================================
   PD CONTROLLER TUNING
   Target: keep left sensor distance at DESIRED_DIST_CM
   ==================================================================== */
#define DESIRED_DIST_CM     12     /* cm — target gap from left wall        */
#define KP                  8.0f   /* Proportional gain — tune empirically  */
#define KD                  4.0f   /* Derivative gain   — tune empirically  */

/* ====================================================================
   MOTOR SPEED CONSTANTS (0–255 PWM duty cycle)
   ==================================================================== */
#define BASE_SPEED          160    /* Nominal forward speed                  */
#define ALIGN_SPEED         120    /* Speed during corner alignment advance  */
#define TURN_SPEED          130    /* Each motor during 90° pivot            */
#define SLOW_SPEED          80     /* Creep speed in POST_TURN / WALL_LOST   */

/* ====================================================================
   MOTOR BALANCE TRIM
   If robot curves right at equal PWM → increase RIGHT_TRIM.
   If robot curves left  at equal PWM → increase LEFT_TRIM.
   Only one should be non-zero.  Start at 0, adjust in steps of 5–10.
   ==================================================================== */
#define LEFT_TRIM           0      /* Subtract from left motor PWM          */
#define RIGHT_TRIM          15     /* Add to right motor PWM                */

/* ====================================================================
   ULTRASONIC SENSOR THRESHOLDS (cm)
   ==================================================================== */
#define WALL_PRESENT_CM     35     /* Wall is "present" if distance <= this  */
#define WALL_LOST_CM        50     /* Wall is "lost"    if distance >  this  */
#define FRONT_SLOW_CM       30     /* Start slowing if front reads <= this   */
#define FRONT_STOP_CM       15     /* Must turn if front reads <= this       */

/* ====================================================================
   FSM TIMING CONSTANTS (milliseconds)
   ==================================================================== */
#define ALIGN_FORWARD_MS    300    /* Advance before left pivot              */
#define TURN_LEFT_MS        450    /* Duration of 90° left pivot             */
#define TURN_RIGHT_MS       450    /* Duration of 90° right pivot            */
#define POST_TURN_TIMEOUT   1000   /* Max wait in POST_TURN before WALL_LOST */
#define WALL_LOST_TIMEOUT   3000   /* Emergency stop timeout in WALL_LOST    */
#define WALL_LOST_DEBOUNCE  500    /* ms left must be absent before WALL_LOST*/
#define BTN_DEBOUNCE_MS     50     /* Start button debounce                  */

/* ====================================================================
   SENSOR SCHEDULING
   ==================================================================== */
#define SENSOR_CYCLE_MS     25     /* Hold each sensor slot for 25 ms        */
/* With 3 sensors: full refresh rate ≈ 75ms */
#define SENSOR_TIMEOUT_MS   25     /* Max wait for echo before declaring OOR */
#define SENSOR_OOR_CM       400    /* Out-of-range distance value            */

/* ====================================================================
   TURN LOG
   ==================================================================== */
#define MAX_TURNS           32     /* Maximum number of turns to record      */

#endif /* CONFIG_H_ */
