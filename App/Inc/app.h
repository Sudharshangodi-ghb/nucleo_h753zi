/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef APP_H
#define APP_H

typedef enum
{
    APP_INIT_SUCCESS = 0,
    APP_INIT_GPIO_FAILED,
    APP_INIT_UART_FAILED,
    APP_INIT_ETHERNET_FAILED
} App_InitResult;

/* Initializes the LED, console, and Ethernet test application.
 * Returns the first initialization failure so main() can stop safely. */
App_InitResult App_Init(void);

/* Runs the application component processing loop indefinitely. */
void App_Run(void);

#endif /* APP_H */