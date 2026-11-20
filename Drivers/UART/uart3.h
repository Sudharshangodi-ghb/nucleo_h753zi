/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef UART3_H
#define UART3_H

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    bool initialized; /* True after USART3 is enabled. */
} Uart3_Status;

/* Initializes USART3 on PD8/PD9 for 115200 baud, 8-N-1.
 * Returns false if initialization is not active after configuration. */
bool Uart3_Init(void);

/* Copies USART3 initialization state to the caller. */
void Uart3_GetStatus(Uart3_Status *status);

/* Sends one character through USART3. */
void Uart3_SendChar(char data);

/* Sends a null-terminated string through USART3. */
void Uart3_SendString(const char *str);

#endif /* UART3_H */
