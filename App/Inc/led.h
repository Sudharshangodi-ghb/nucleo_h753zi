/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_LED_H
#define APP_LED_H

#include <stdbool.h>

typedef struct
{
    bool initialized; /* True after GPIO and SysTick setup complete. */
    bool on;          /* True while PB0 is driven high. */
} Led_Status;

/* Initializes LD1 on PB0 and starts the 1 kHz SysTick timebase.
 * Returns false if GPIO configuration or SysTick setup fails. */
bool Led_Init(void);

/* Toggles LD1 once every 1000 ms and prints the resulting state.
 * This function is safe to call repeatedly from the main loop. */
void Led_Process(void);

/* Copies LED initialization and output state to the caller. */
void Led_GetStatus(Led_Status *status);

#endif /* APP_LED_H */
