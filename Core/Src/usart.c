/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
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
#include "usart.h"
#include "ring-buffer.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* USART3 init function */

void MX_USART3_UART_Init(void)
{
    LL_USART_InitTypeDef USART_InitStruct = {0};
    LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

    // Set USART clock source
    LL_RCC_SetUSARTClockSource(LL_RCC_USART234578_CLKSOURCE_PCLK1);

    // Enable peripheral clocks
    LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART3);
    LL_AHB4_GRP1_EnableClock(LL_AHB4_GRP1_PERIPH_GPIOD);

    /**USART3 GPIO Configuration
      PD8   ------> USART3_TX
      PD9   ------> USART3_RX
    */
    GPIO_InitStruct.Pin = STLK_VCP_RX_Pin|STLK_VCP_TX_Pin;
    GPIO_InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
    GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
    GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
    GPIO_InitStruct.Alternate = LL_GPIO_AF_7;
    LL_GPIO_Init(GPIOD, &GPIO_InitStruct);

    // USART3 interrupt setup
    NVIC_SetPriority(USART3_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 0, 0));
    NVIC_EnableIRQ(USART3_IRQn);

    // Configure USART3
    USART_InitStruct.PrescalerValue = LL_USART_PRESCALER_DIV1;
    USART_InitStruct.BaudRate = 115200;
    USART_InitStruct.DataWidth = LL_USART_DATAWIDTH_8B;
    USART_InitStruct.StopBits = LL_USART_STOPBITS_1;
    USART_InitStruct.Parity = LL_USART_PARITY_NONE;
    USART_InitStruct.TransferDirection = LL_USART_DIRECTION_TX_RX;
    USART_InitStruct.HardwareFlowControl = LL_USART_HWCONTROL_NONE;
    USART_InitStruct.OverSampling = LL_USART_OVERSAMPLING_16;
    LL_USART_Init(USART3, &USART_InitStruct);

    LL_USART_SetTXFIFOThreshold(USART3, LL_USART_FIFOTHRESHOLD_1_8);
    LL_USART_SetRXFIFOThreshold(USART3, LL_USART_FIFOTHRESHOLD_1_8);
    LL_USART_DisableFIFO(USART3);
    LL_USART_ConfigAsyncMode(USART3);

    // Enable USART3 peripheral
    LL_USART_Enable(USART3);

    // Wait until TX and RX are ready
    while((!LL_USART_IsActiveFlag_TEACK(USART3)) || (!LL_USART_IsActiveFlag_REACK(USART3)))
    {
    }

    // Enable RXNE interrupt to trigger USART3_IRQHandler
    LL_USART_EnableIT_RXNE(USART3);
}


/* USER CODE BEGIN 1 */
// Send string over UART (blocking)
#define RING_BUFFER_SIZE (128) // For maximum of ~10ms of latency

static ring_buffer_t rb = {0U};
static uint8_t data_buffer[RING_BUFFER_SIZE] = {0U};

void USART3_IRQHandler(void) {
  const bool overrun_occurred = LL_USART_IsActiveFlag_ORE(USART3) == 1;
  const bool received_data = LL_USART_IsActiveFlag_RXNE(USART3) == 1;

  if (received_data || overrun_occurred) {
    if (!ring_buffer_write(&rb, (uint8_t)LL_USART_ReceiveData8(USART3))) {
      // Handle failure?
    }
  }
}

void uart_setup(void) {
  ring_buffer_setup(&rb, data_buffer, RING_BUFFER_SIZE);
}

void uart_teardown(void) {
}

void uart_write(uint8_t* data, const uint32_t length) {
  for (uint32_t i = 0; i < length; i++) {
    uart_write_byte(data[i]);
  }
}

void uart_write_byte(uint8_t data) {
    while (!LL_USART_IsActiveFlag_TXE(USART3)) {
        // wait until TX buffer empty
    }
    LL_USART_TransmitData8(USART3, data);

    // Optional: wait until transmission complete
    while (!LL_USART_IsActiveFlag_TC(USART3)) {
        // wait until byte has fully transmitted
    }
}

uint32_t uart_read(uint8_t* data, const uint32_t length) {
  if (length == 0) {
    return 0;
  }

  for (uint32_t bytes_read = 0; bytes_read < length; bytes_read++) {
    if (!ring_buffer_read(&rb, &data[bytes_read])) {
      return bytes_read;
    }
  }

  return length;
}

uint8_t uart_read_byte(void) {
  uint8_t byte = 0;
  (void)uart_read(&byte, 1);
  return byte;
}

bool uart_data_available(void) {
  return !ring_buffer_empty(&rb);
}
/* USER CODE END 1 */
