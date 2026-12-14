#include "board.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "stm32h7xx_hal.h"

static UART_HandleTypeDef huart3;
static IWDG_HandleTypeDef hiwdg;

static void error_halt(void)
{
    /* Power stages are driven off by hardware defaults (pull-downs) when the
     * MCU stops servicing the watchdog, so halting here is the safe outcome. */
    __disable_irq();
    for (;;) {
    }
}

/*
 * HSI (64 MHz) -> PLL1 -> 400 MHz SYSCLK, AHB 200 MHz, APBx 100 MHz.
 * The H743 has no SMPS, so the internal LDO supplies the core.
 * [PROJECT] Switch to the HSE (8 MHz ST-LINK MCO on the Nucleo, a crystal on
 * the cycler PCB) for better accuracy. Re-check VOS and flash latency against
 * the datasheet for your exact part and silicon revision.
 */
static void clock_config(void)
{
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};

    HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {
    }

    osc.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState            = RCC_HSI_DIV1;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState        = RCC_PLL_ON;
    osc.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
    osc.PLL.PLLM            = 32;                 /* 64 MHz / 32 = 2 MHz   */
    osc.PLL.PLLN            = 400;                /* VCO = 800 MHz         */
    osc.PLL.PLLP            = 2;                  /* SYSCLK = 400 MHz      */
    osc.PLL.PLLQ            = 4;
    osc.PLL.PLLR            = 2;
    osc.PLL.PLLRGE          = RCC_PLL1VCIRANGE_1; /* 1..2 MHz input        */
    osc.PLL.PLLVCOSEL       = RCC_PLL1VCOWIDE;
    osc.PLL.PLLFRACN        = 0;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
        error_halt();
    }

    clk.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1
                       | RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_D3PCLK1 | RCC_CLOCKTYPE_D1PCLK1;
    clk.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    clk.SYSCLKDivider  = RCC_SYSCLK_DIV1;
    clk.AHBCLKDivider  = RCC_HCLK_DIV2;
    clk.APB3CLKDivider = RCC_APB3_DIV2;
    clk.APB1CLKDivider = RCC_APB1_DIV2;
    clk.APB2CLKDivider = RCC_APB2_DIV2;
    clk.APB4CLKDivider = RCC_APB4_DIV2;
    if (HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_2) != HAL_OK) {
        error_halt();
    }
}

static void gpio_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    g.Mode  = GPIO_MODE_OUTPUT_PP;
    g.Pull  = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Pin   = GPIO_PIN_0 | GPIO_PIN_14;           /* LD1, LD3 */
    HAL_GPIO_Init(GPIOB, &g);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0 | GPIO_PIN_14, GPIO_PIN_RESET);

    g.Mode = GPIO_MODE_INPUT;                     /* B1 */
    g.Pull = GPIO_NOPULL;
    g.Pin  = GPIO_PIN_13;
    HAL_GPIO_Init(GPIOC, &g);
}

static void uart_init(void)
{
    GPIO_InitTypeDef g = {0};

    __HAL_RCC_USART3_CLK_ENABLE();
    g.Pin       = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode      = GPIO_MODE_AF_PP;
    g.Pull      = GPIO_NOPULL;
    g.Speed     = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOD, &g);

    huart3.Instance            = USART3;
    huart3.Init.BaudRate       = 115200;
    huart3.Init.WordLength     = UART_WORDLENGTH_8B;
    huart3.Init.StopBits       = UART_STOPBITS_1;
    huart3.Init.Parity         = UART_PARITY_NONE;
    huart3.Init.Mode           = UART_MODE_TX_RX;
    huart3.Init.HwFlowCtl      = UART_HWCONTROL_NONE;
    huart3.Init.OverSampling   = UART_OVERSAMPLING_16;
    huart3.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    if (HAL_UART_Init(&huart3) != HAL_OK) {
        error_halt();
    }
}

/* ~1 s timeout: LSI ~32 kHz / 32 prescaler = ~1 kHz, reload 1000. */
static void watchdog_init(void)
{
#ifndef NDEBUG
    __HAL_DBGMCU_FREEZE_IWDG1();   /* do not reset while halted in the debugger */
#endif
    hiwdg.Instance       = IWDG1;
    hiwdg.Init.Prescaler = IWDG_PRESCALER_32;
    hiwdg.Init.Window    = IWDG_WINDOW_DISABLE;
    hiwdg.Init.Reload    = 1000;
    if (HAL_IWDG_Init(&hiwdg) != HAL_OK) {
        error_halt();
    }
}

void board_init(void)
{
    SCB_EnableICache();
    HAL_Init();
    clock_config();
    gpio_init();
    uart_init();
    watchdog_init();
}

uint32_t board_millis(void)
{
    return HAL_GetTick();
}

void board_watchdog_kick(void)
{
    (void)HAL_IWDG_Refresh(&hiwdg);
}

void board_led_run(bool on)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

void board_led_fault(bool on)
{
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

bool board_button_pressed(void)
{
    return HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_SET;
}

void board_log(const char *fmt, ...)
{
    char    buf[160];
    va_list ap;

    va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > 0) {
        const uint16_t len = (n < (int)sizeof(buf)) ? (uint16_t)n : (uint16_t)(sizeof(buf) - 1u);
        (void)HAL_UART_Transmit(&huart3, (uint8_t *)buf, len, 50);
    }
}
