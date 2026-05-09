/*******************************************************************************
 * encoder.h — Quadrature encoder driver via INT0 / INT1
 *
 * MCAL Layer | ATmega328P bare-metal
 *
 * Encoder Channel A of Motor A → INT0 (PD2)
 * Encoder Channel A of Motor B → INT1 (PD3)
 * Both rising-edge triggered.
 ******************************************************************************/
#ifndef ENCODER_H_
#define ENCODER_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize external interrupts INT0 and INT1 for encoder counting.
 *        Configures rising-edge trigger, enables both interrupts, calls sei().
 */
void Encoder_Init(void);

/**
 * @brief Reset both encoder counters to zero (atomic).
 */
void Encoder_Reset(void);

/**
 * @brief Atomic read of Motor A (left) encoder pulse count.
 * @return Cumulative pulse count since last reset.
 */
int32_t Encoder_GetA(void);

/**
 * @brief Atomic read of Motor B (right) encoder pulse count.
 * @return Cumulative pulse count since last reset.
 */
int32_t Encoder_GetB(void);

#ifdef __cplusplus
}
#endif

#endif /* ENCODER_H_ */
