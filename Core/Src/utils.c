/*
-----------
Utils from Charles Marseille, Lynkz Instruments, 2026
-----------
*/
#include "utils.h"
#include "gpio.h"
#include "i2c.h"
#include "usart.h"

extern RTC_HandleTypeDef hrtc;

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure LSE Drive Capability
  * High drive capability (LSEDRV[1:0] = 11) per ST guidance, given the
  * on-board SubGHz radio's RF activity is a plausible noise source for a
  * low-drive 32.768kHz oscillator sharing the same board.
  */
  HAL_PWR_EnableBkUpAccess();
  __HAL_RCC_LSEDRIVE_CONFIG(RCC_LSEDRIVE_HIGH);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_LSE|RCC_OSCILLATORTYPE_MSI;
  RCC_OscInitStruct.LSEState = RCC_LSE_ON;
  RCC_OscInitStruct.MSIState = RCC_MSI_ON;
  RCC_OscInitStruct.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.MSIClockRange = RCC_MSIRANGE_6;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler(ERROR_RCC_OSC_CONFIG);
  }

  /** Configure the SYSCLKSource, HCLK, PCLK1 and PCLK2 clocks dividers
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK3|RCC_CLOCKTYPE_HCLK
                              |RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1
                              |RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_MSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.AHBCLK3Divider = RCC_SYSCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler(ERROR_RCC_CLOCK_CONFIG);
  }
}

void EnterShutdown(struct AppConfig_s config)
{
    LoRaWAN_DeInit();
    app_accel_enter_low_power();
    HAL_I2C_DeInit(&hi2c1);
    HAL_NVIC_EnableIRQ(BMA400_INT_EXTI_IRQn);
    HAL_RTCEx_DeactivateWakeUpTimer(&hrtc);
    print("Entering shutdown mode.\r\n");
    HAL_UART_DeInit(&huart2);
    __HAL_GPIO_EXTI_CLEAR_IT(BMA400_INT_PIN);
    __HAL_PWR_CLEAR_FLAG(PWR_FLAG_WU);
    HAL_RTCEx_SetWakeUpTimer_IT(&hrtc, (config.sleep_time_minutes * 60), RTC_WAKEUPCLOCK_CK_SPRE_16BITS, 0);

    gpio_release_led(); // Analog (high-Z): no current path through the active-low LED during shutdown

    /* STM32WL5M is a dual-core WL55: the system only enters the lowest mode
     * BOTH CPUs allow. HAL_PWREx_EnterSHUTDOWNMode() sets CPU1's LPMS only;
     * CPU2 (never booted) stays at its reset LPMS, so the system stopped in a
     * lighter mode with LSI running - and the IWDG then reset it. */
    MODIFY_REG(PWR->C2CR1, PWR_C2CR1_LPMS, PWR_LOWPOWERMODE_SHUTDOWN);

    HAL_SuspendTick();
    HAL_PWREx_EnterSHUTDOWNMode();
}

/* Robust print function supporting %d and %f (single or multiple) using va_list
*/
void print(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    const char *p = fmt;
    while (*p) {
        if (*p == '%') {
            p++;
            if (*p == 'd') {
                int ival = va_arg(args, int);
                printf("%d", ival);
                p++;
            } else if (*p == 'f') {
                double dval = va_arg(args, double);
                int32_t val_int = (int32_t)(dval * 1000.0f);
                printf("%s%d.%03d", (val_int < 0) ? "-" : "", abs(val_int)/1000, abs(val_int)%1000);
                p++;
            } else if (*p == '%') {
                putchar('%');
                p++;
            } else {
                // Unknown format, print as is
                putchar('%');
            }
        } else {
            putchar(*p);
            p++;
        }
    }
    va_end(args);
}

void LM_Delay(uint32_t delay_ms, uint32_t start_time_ms)
{
    uint32_t start = start_time_ms ? start_time_ms : HAL_GetTick();
    uint32_t elapsed;
    while ((elapsed = HAL_GetTick() - start) < delay_ms) {
        LoRaWAN_ProcessAndIdle(delay_ms - elapsed);
    }
}
