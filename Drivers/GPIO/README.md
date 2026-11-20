# GPIO and LED

The GPIO driver provides register-level input, output, alternate-function, and
analog configuration for STM32H753 GPIO ports.

```c
void Gpio_Init(GPIO_TypeDef *port, uint32_t pin,
               GpioMode mode, GpioOutputType output_type,
               GpioPull pull);
void Gpio_Write(GPIO_TypeDef *port, uint32_t pin, bool high);
void Gpio_Toggle(GPIO_TypeDef *port, uint32_t pin);
bool Gpio_Read(GPIO_TypeDef *port, uint32_t pin);
```

The board-specific LED driver uses the generic GPIO API:

| LED | Pin | Polarity |
|---|---|---|
| LD1 (green) | PB0 | Active high |

The application LED API is declared in `App/Inc/led.h`:

```c
bool Led_Init(void);
void Led_Toggle(void);
void Led_Process(void);
void Led_GetStatus(Led_Status *status);
```

`Led_Process()` uses the SysTick 1 kHz update and toggles LD1 once per second.
`Led_GetStatus()` reports whether initialization succeeded and the current
PB0 output state. Keep board wiring in the application LED implementation and
register operations in `gpio.c`.
