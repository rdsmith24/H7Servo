/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : main.c
 * @brief          : Main program body
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2025 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"
#include "stm32h7xx_it.h"
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define SERVO_TICKS_MIN 100 // 1.0 ms
#define SERVO_TICKS_MAX 200 // 2.0 ms
#define RX_BUF_LEN 128
static char cmd_buf[RX_BUF_LEN];  // Buffer to store current command being typed
static uint32_t cmd_index = 0;    // Current index in command buffer
static char echo_buf[RX_BUF_LEN]; // Buffer to collect characters to echo back
static uint32_t echo_index = 0;   // Current index in echo buffer
char tx_buf[64];                  // Temporary buffer for response messages
int len = 0;                      // Length of message to send

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MPU_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
 * @brief  The application entry point.
 * @retval int
 */
int main(void)
{
    MPU_Config();
    LL_APB4_GRP1_EnableClock(LL_APB4_GRP1_PERIPH_SYSCFG);
    NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    SystemClock_Config();

    MX_GPIO_Init();
    MX_TIM2_Init();
    MX_USART3_UART_Init();

    LL_USART_Enable(USART3);
    LL_USART_EnableDirectionTx(USART3);
    LL_USART_EnableDirectionRx(USART3);
    NVIC_SetPriority(USART3_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 0, 0));
    NVIC_EnableIRQ(USART3_IRQn);

    // Enable TIM2 PWM channel
    LL_TIM_CC_EnableChannel(TIM2, LL_TIM_CHANNEL_CH1);
    LL_TIM_EnableCounter(TIM2);
    LL_TIM_EnableAllOutputs(TIM2);

    // Servo centered
    LL_TIM_OC_SetCompareCH1(TIM2, SERVO_TICKS_MIN + (SERVO_TICKS_MAX - SERVO_TICKS_MIN) / 2);

    uart_setup();

    // Main loop
    while (1)
    {
        // --- Process all available bytes from UART ---
        while (uart_data_available())
        {
            char c = (char)uart_read_byte(); // Read one byte

            // --- Check for Enter key ---
            if (c == '\r' || c == '\n')
            {
                // Append CRLF to echo buffer
                if (echo_index < (RX_BUF_LEN - 2))
                {
                    echo_buf[echo_index++] = '\r';
                    echo_buf[echo_index++] = '\n';
                }

                // Flush echo buffer
                if (echo_index > 0)
                {
                    uart_write((uint8_t *)echo_buf, echo_index);
                    echo_index = 0;
                }

                // Null-terminate command buffer
                cmd_buf[cmd_index] = '\0';

                if (cmd_index > 0)
                {
                    char cmd_type = toupper((unsigned char)cmd_buf[0]);

                    // --- Process S command ---
                    if (cmd_type == 'S')
                    {
                        int angle = atoi(&cmd_buf[1]);
                        if (angle >= 0 && angle <= 180)
                        {
                            int ccr = SERVO_TICKS_MIN +
                                      (angle * (SERVO_TICKS_MAX - SERVO_TICKS_MIN)) / 180;
                            LL_TIM_OC_SetCompareCH1(TIM2, ccr);

                            len = snprintf(tx_buf, sizeof(tx_buf), "Servo angle of %d, set OK\r\n", angle);
                            uart_write((uint8_t *)tx_buf, len);
                        }
                        else
                        {
                            len = snprintf(tx_buf, sizeof(tx_buf), "Error: angle of %d, out of range\r\n", angle);
                            uart_write((uint8_t *)tx_buf, len);
                        }
                    }
                    // --- Process P command ---
                    else if (cmd_type == 'P')
                    {
                        int percent = atoi(&cmd_buf[1]);
                        if (percent >= 0 && percent <= 100)
                        {
                            int ccr = SERVO_TICKS_MIN +
                                      (percent * (SERVO_TICKS_MAX - SERVO_TICKS_MIN)) / 100;
                            LL_TIM_OC_SetCompareCH1(TIM2, ccr);

                            len = snprintf(tx_buf, sizeof(tx_buf), "Servo percent of %d, set OK\r\n", percent);
                            uart_write((uint8_t *)tx_buf, len);
                        }
                        else
                        {
                            len = snprintf(tx_buf, sizeof(tx_buf), "Error: percent of %d, out of range\r\n", percent);
                            uart_write((uint8_t *)tx_buf, len);
                        }
                    }
                    else
                    {
                        len = snprintf(tx_buf, sizeof(tx_buf), "Unknown command\r\n");
                        uart_write((uint8_t *)tx_buf, len);
                    }
                }

                cmd_index = 0; // Reset command buffer
            }
            else
            {
                // --- Echo character into buffer ---
                if (echo_index < (RX_BUF_LEN - 1))
                {
                    echo_buf[echo_index++] = c;
                }

                // --- Store in command buffer ---
                if (cmd_index < (RX_BUF_LEN - 1))
                {
                    cmd_buf[cmd_index++] = c;
                }
                else // Buffer overflow
                {
                    cmd_index = 0;
                    echo_index = 0;
                    len = snprintf(tx_buf, sizeof(tx_buf), "\r\nError: command too long\r\n");
                    uart_write((uint8_t *)tx_buf, len);
                }
            }
        }

        // --- Flush any remaining echoed characters ---
        if (echo_index > 0)
        {
            uart_write((uint8_t *)echo_buf, echo_index);
            echo_index = 0;
        }
    }
}

/**
 * @brief System Clock Configuration
 * @retval None
 */
void SystemClock_Config(void)
{
    LL_FLASH_SetLatency(LL_FLASH_LATENCY_3);
    while (LL_FLASH_GetLatency() != LL_FLASH_LATENCY_3)
    {
    }
    LL_PWR_ConfigSupply(LL_PWR_LDO_SUPPLY);
    LL_PWR_SetRegulVoltageScaling(LL_PWR_REGU_VOLTAGE_SCALE0);
    while (LL_PWR_IsActiveFlag_VOS() == 0)
    {
    }
    LL_RCC_HSE_Enable();

    /* Wait till HSE is ready */
    while (LL_RCC_HSE_IsReady() != 1)
    {
    }
    LL_RCC_PLL_SetSource(LL_RCC_PLLSOURCE_HSE);
    LL_RCC_PLL1P_Enable();
    LL_RCC_PLL1_SetVCOInputRange(LL_RCC_PLLINPUTRANGE_8_16);
    LL_RCC_PLL1_SetVCOOutputRange(LL_RCC_PLLVCORANGE_WIDE);
    LL_RCC_PLL1_SetM(1);
    LL_RCC_PLL1_SetN(68);
    LL_RCC_PLL1_SetP(1);
    LL_RCC_PLL1_SetQ(4);
    LL_RCC_PLL1_SetR(2);
    LL_RCC_PLL1_SetFRACN(6144);
    LL_RCC_PLL1FRACN_Enable();
    LL_RCC_PLL1_Enable();

    /* Wait till PLL is ready */
    while (LL_RCC_PLL1_IsReady() != 1)
    {
    }

    /* Intermediate AHB prescaler 2 when target frequency clock is higher than 80 MHz */
    LL_RCC_SetAHBPrescaler(LL_RCC_AHB_DIV_2);

    LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL1);

    /* Wait till System clock is ready */
    while (LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL1)
    {
    }
    LL_RCC_SetSysPrescaler(LL_RCC_SYSCLK_DIV_1);
    LL_RCC_SetAHBPrescaler(LL_RCC_AHB_DIV_2);
    LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_2);
    LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_2);
    LL_RCC_SetAPB3Prescaler(LL_RCC_APB3_DIV_2);
    LL_RCC_SetAPB4Prescaler(LL_RCC_APB4_DIV_2);

    LL_Init1msTick(550000000);

    LL_SetSystemCoreClock(550000000);
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* MPU Configuration */

void MPU_Config(void)
{

    /* Disables the MPU */
    LL_MPU_Disable();

    /** Initializes and configures the Region and the memory to be protected
     */
    LL_MPU_ConfigRegion(LL_MPU_REGION_NUMBER0, 0x87, 0x0, LL_MPU_REGION_SIZE_4GB | LL_MPU_TEX_LEVEL0 | LL_MPU_REGION_NO_ACCESS | LL_MPU_INSTRUCTION_ACCESS_DISABLE | LL_MPU_ACCESS_SHAREABLE | LL_MPU_ACCESS_NOT_CACHEABLE | LL_MPU_ACCESS_NOT_BUFFERABLE);
    /* Enables the MPU */
    LL_MPU_Enable(LL_MPU_CTRL_PRIVILEGED_DEFAULT);
}

/**
 * @brief  This function is executed in case of error occurrence.
 * @retval None
 */
void Error_Handler(void)
{
    /* USER CODE BEGIN Error_Handler_Debug */
    /* User can add his own implementation to report the HAL error return state */
    __disable_irq();
    while (1)
    {
    }
    /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
 * @brief  Reports the name of the source file and the source line number
 *         where the assert_param error has occurred.
 * @param  file: pointer to the source file name
 * @param  line: assert_param error line source number
 * @retval None
 */
void assert_failed(uint8_t *file, uint32_t line)
{
    /* USER CODE BEGIN 6 */
    /* User can add his own implementation to report the file name and line number,
       ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
    /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
