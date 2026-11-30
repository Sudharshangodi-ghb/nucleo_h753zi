/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stddef.h>

#include "led.h"

#include "gpio.h"
#include "stm32h753xx.h"
#include "system_stm32h7xx.h"

/* Board wiring: LD1 is GPIOB pin 0 and is active-high. */
#define LED_GPIO_PORT GPIOB
#define LED_GPIO_PIN 0U
#define LED_TOGGLE_INTERVAL_MS 1000U

static bool led_initialized;
/* SysTick_Handler increments this counter once per millisecond. */
static volatile uint32_t led_tick_ms;
/* Tick value when LD1 last changed state. */
static uint32_t led_last_toggle_ms;

/* SysTick runs at 1 kHz to provide millisecond elapsed time. */
void SysTick_Handler(void)
{
    led_tick_ms++;
}

bool Led_Init(void)
{
    led_initialized = false;

    /* Reuse the generic GPIO output configuration for board LED wiring. */
    if (!Gpio_Init(LED_GPIO_PORT, LED_GPIO_PIN,
                   GPIO_MODE_OUTPUT, GPIO_PUSH_PULL, GPIO_NO_PULL))
    {
        return false;
    }

    /* SysTick reload value for one millisecond at the current core clock. */
    uint32_t systick_ticks = SystemCoreClock / 1000U;
    led_tick_ms = 0U;
    led_last_toggle_ms = 0U;
    if (systick_ticks == 0U || SysTick_Config(systick_ticks) != 0U)
    {
        return false;
    }

    /* LD1 is active-high, so driving PB0 low starts it in the OFF state. */
    Gpio_Write(LED_GPIO_PORT, LED_GPIO_PIN, false);
    led_initialized = true;
    return true;
}

void Led_Process(void)
{
    if (!led_initialized)
    {
        return;
    }

    uint32_t now_ms = led_tick_ms;
    if ((uint32_t)(now_ms - led_last_toggle_ms) < LED_TOGGLE_INTERVAL_MS)
    {
        return;
    }

    /* Store the current tick so the next state change is one sec interval later. */
    led_last_toggle_ms = now_ms;
    Gpio_Toggle(LED_GPIO_PORT, LED_GPIO_PIN);

    Led_Status status = {0};
    Led_GetStatus(&status);
    printf("[LED] LD1 %s\r\n", status.on ? "ON" : "OFF");
}

void Led_GetStatus(Led_Status *status)
{
    if (status == NULL)
    {
        return;
    }

    status->initialized = led_initialized;
    status->on = led_initialized && Gpio_Read(LED_GPIO_PORT, LED_GPIO_PIN);
}
