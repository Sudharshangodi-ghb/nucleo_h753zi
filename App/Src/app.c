/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include "app.h"
#include "testapp_eth.h"
#include "led.h"
#include "uart3.h"

/* Runs one non-blocking update pass for each application component. */
static void App_ComponentsProcess(void)
{
    TestAppEth_Process();
    Led_Process();
}

/* Initializes peripherals in dependency order and reports startup state. */
App_InitResult App_Init(void)
{
    uint8_t uart_no = 3;
    bool gpio_initialized;
    Uart3_Status uart_status = {0};
    Led_Status led_status = {0};

    /* Reset_Handler has already configured power and the reset clock state. */
    /* LED initialization also enables GPIOB and configures PB0. */
    gpio_initialized = Led_Init();

    /* Initialize the console before reporting peripheral status. */
    if (!Uart3_Init())
    {
        return APP_INIT_UART_FAILED;
    }

    /* Query public status APIs; application code does not inspect driver internals. */
    Uart3_GetStatus(&uart_status);
    Led_GetStatus(&led_status);

    printf("\r\n");
    printf("================================\r\n");
    printf(" STM32H753ZI Bare-Metal App\r\n");
    printf("================================\r\n");

    if (gpio_initialized && led_status.initialized)
    {
        printf("[INIT] GPIO/LED initialization OK\r\n");
    }
    else
    {
        printf("[INIT] GPIO/LED initialization FAILED\r\n");
        return APP_INIT_GPIO_FAILED;
    }

    printf("[INIT] USART%d initialization %s\r\n",
           uart_no, uart_status.initialized ? "OK" : "FAILED");
    if (!uart_status.initialized)
    {
        return APP_INIT_UART_FAILED;
    }

    if (!TestAppEth_Init())
    {
        return APP_INIT_ETHERNET_FAILED;
    }

    printf("[INIT] LD1 configured on PB0\r\n");
    return APP_INIT_SUCCESS;
}

void App_Run(void)
{
    printf("\r\n[APP] Application started\r\n");

    while (1)
    {
        App_ComponentsProcess();
    }
}
