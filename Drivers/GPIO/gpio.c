/*
 * Copyright (c) 2026 Eximietas Software Pvt Limited
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "gpio.h"

/* Maps an STM32H7 GPIO peripheral instance to its AHB4 clock-enable bit. */
static bool Gpio_EnablePortClock(GPIO_TypeDef *port)
{
    uint32_t clock_enable_bit = 0U;

    if (port == GPIOA)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOAEN;
    }
    else if (port == GPIOB)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOBEN;
    }
    else if (port == GPIOC)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOCEN;
    }
    else if (port == GPIOD)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIODEN;
    }
    else if (port == GPIOE)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOEEN;
    }
    else if (port == GPIOF)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOFEN;
    }
    else if (port == GPIOG)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOGEN;
    }
    else if (port == GPIOH)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOHEN;
    }
#ifdef GPIOI
    else if (port == GPIOI)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOIEN;
    }
#endif
#ifdef GPIOJ
    else if (port == GPIOJ)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOJEN;
    }
#endif
#ifdef GPIOK
    else if (port == GPIOK)
    {
        clock_enable_bit = RCC_AHB4ENR_GPIOKEN;
    }
#endif
    else
    {
        return false;
    }

    RCC->AHB4ENR |= clock_enable_bit;
    (void)RCC->AHB4ENR;
    return (RCC->AHB4ENR & clock_enable_bit) != 0U;
}

bool Gpio_Init(GPIO_TypeDef *port, uint32_t pin,
               GpioMode mode, GpioOutputType output_type,
               GpioPull pull)
{
    if (port == NULL || pin > 15U ||
        mode > GPIO_MODE_ANALOG ||
        output_type > GPIO_OPEN_DRAIN ||
        pull > GPIO_PULL_DOWN ||
        !Gpio_EnablePortClock(port))
    {
        return false;
    }

    uint32_t pin_position = pin * 2U;

    port->MODER &= ~(3U << pin_position);
    port->MODER |= ((uint32_t)mode << pin_position);

    port->OTYPER &= ~(1U << pin);
    port->OTYPER |= ((uint32_t)output_type << pin);

    port->PUPDR &= ~(3U << pin_position);
    port->PUPDR |= ((uint32_t)pull << pin_position);

    port->OSPEEDR &= ~(3U << pin_position);
    port->OSPEEDR |= (3U << pin_position);
    return true;
}

void Gpio_Write(GPIO_TypeDef *port, uint32_t pin, bool high)
{
    if (port == NULL || pin > 15U)
    {
        return;
    }

    if (high)
    {
        port->BSRR = (1U << pin);
    }
    else
    {
        port->BSRR = (1U << (pin + 16U));
    }
}

void Gpio_Toggle(GPIO_TypeDef *port, uint32_t pin)
{
    if (port != NULL && pin <= 15U)
    {
        port->ODR ^= (1U << pin);
    }
}

bool Gpio_Read(GPIO_TypeDef *port, uint32_t pin)
{
    if (port == NULL || pin > 15U)
    {
        return false;
    }

    return (port->IDR & (1U << pin)) != 0U;
}
