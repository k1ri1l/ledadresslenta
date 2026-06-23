/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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
#include "i2c.h"
#include "i2s.h"
#include "spi.h"
#include "usart.h"
#include "usb_host.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "ssd1306_fonts.h"
#include <stdio.h>
#include "ssd1306.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MAX_LED     4
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
uint8_t red = 0;
uint8_t green = 0;
uint8_t blue = 0;
uint8_t brightness = 120;
char rxBuffer[32];
extern SPI_HandleTypeDef hspi1;

uint8_t ws2812_buffer[(24 * MAX_LED) + 50];
uint32_t rainbow_offset = 0;
typedef enum
{
    MENU_RAINBOW = 0,
    MENU_RED,
    MENU_GREEN,
    MENU_BLUE,
    MENU_BRIGHTNESS,
    MENU_COUNT
} MenuItem_t;

volatile int8_t encoderDir = 0;
volatile uint8_t buttonPressed = 0;

uint8_t menuIndex = 0;
uint8_t menuActive = 0;

const char *menuText[MENU_COUNT] =
{
    "Rainbow",
    "Red",
    "Green",
    "Blue",
    "Brightness"
};
volatile uint8_t menuUpdate = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void MX_USB_HOST_Process(void);

/* USER CODE BEGIN PFP */
void WS2812_Send(void);
void Set_LED(uint16_t LEDnum, uint8_t R, uint8_t G, uint8_t B);
void Set_All_LED(uint8_t R, uint8_t G, uint8_t B);
void Rainbow_Cycle(uint8_t speed);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
void Set_LED(uint16_t LEDnum, uint8_t R, uint8_t G, uint8_t B)
{
    if (LEDnum >= MAX_LED) return;

    uint32_t color = ((G << 16) | (R << 8) | B);
    uint16_t offset = LEDnum * 24;

    for (int i = 23; i >= 0; i--)
    {
        ws2812_buffer[offset++] = (color & (1 << i)) ? 0b110 : 0b100;   // 2.5 Мбит/с
    }
}

void Set_All_LED(uint8_t R, uint8_t G, uint8_t B)
{
    for (uint16_t i = 0; i < MAX_LED; i++)
        Set_LED(i, R, G, B);
}

void WS2812_Send(void)
{
    for (int i = 24 * MAX_LED; i < (24 * MAX_LED + 50); i++)
        ws2812_buffer[i] = 0x00;

    HAL_SPI_Transmit(&hspi1, ws2812_buffer, 24*MAX_LED + 50, HAL_MAX_DELAY);
}

// Плавная радуга (Wheel)
void Wheel(uint8_t pos, uint8_t *r, uint8_t *g, uint8_t *b)
{
    pos = 255 - pos;
    if (pos < 85)
    {
        *r = 255 - pos * 3;
        *g = 0;
        *b = pos * 3;
    }
    else if (pos < 170)
    {
        pos -= 85;
        *r = 0;
        *g = pos * 3;
        *b = 255 - pos * 3;
    }
    else
    {
        pos -= 170;
        *r = pos * 3;
        *g = 255 - pos * 3;
        *b = 0;
    }
}

// Основная функция радуги
void Rainbow_Cycle(uint8_t speed)
{
    for (uint16_t i = 0; i < MAX_LED; i++)
    {
        uint8_t r, g, b;
        Wheel((i * 256 / MAX_LED + rainbow_offset) & 255, &r, &g, &b);
        Set_LED(i, r, g, b);
    }
    WS2812_Send();
    rainbow_offset = (rainbow_offset + speed) % 256;   // скорость анимации
}
void DrawMenu(void)
{
    ssd1306_Fill(Black);

    for(uint8_t i = 0; i < MENU_COUNT; i++)
    {
        char line[20];

        if(i == menuIndex)
            sprintf(line, "> %s", menuText[i]);
        else
            sprintf(line, "  %s", menuText[i]);

        ssd1306_SetCursor(0, i * 12);
        ssd1306_WriteString(line, Font_7x10, White);
    }

    ssd1306_UpdateScreen();
}
uint8_t lastCLK = 0;



void Encoder_Process(void)
{
    uint8_t clk = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0);

    if(clk != lastCLK)
    {
        if(HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_1) != clk)
        {
            encoderDir = 1;
        }
        else
        {
            encoderDir = -1;
        }

        lastCLK = clk;   // 🔥 ВАЖНО: перенос сюда
    }

    if(HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2) == GPIO_PIN_RESET)
    {
        HAL_Delay(20);

        if(HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2) == GPIO_PIN_RESET)
        {
            buttonPressed = 1;
            while(HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_2) == GPIO_PIN_RESET);
        }
    }
}


void Menu_Process(void)
{
    if(encoderDir > 0)
    {
        if(menuIndex < MENU_COUNT - 1)
            menuIndex++;
        else
            menuIndex = 0;

        encoderDir = 0;
        
    }

    if(encoderDir < 0)
    {
        if(menuIndex == 0)
            menuIndex = MENU_COUNT - 1;
        else
            menuIndex--;

        encoderDir = 0;
        menuUpdate = 1;
    }

    if(buttonPressed)
    {
        buttonPressed = 0;

        switch(menuIndex)
        {
            case MENU_RAINBOW:
                menuActive = MENU_RAINBOW;
                break;

            case MENU_RED:
                menuActive = MENU_RED;
                Set_All_LED(255,0,0);
                WS2812_Send();
                break;

            case MENU_GREEN:
                menuActive = MENU_GREEN;
                Set_All_LED(0,255,0);
                WS2812_Send();
                break;

            case MENU_BLUE:
                menuActive = MENU_BLUE;
                Set_All_LED(0,0,255);
                WS2812_Send();
                break;

            case MENU_BRIGHTNESS:
                menuActive = MENU_BRIGHTNESS;
                break;
        }
    }
}
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_I2S3_Init();
  MX_SPI1_Init();
  MX_USART2_UART_Init();
  MX_USB_HOST_Init();
  /* USER CODE BEGIN 2 */
  if(HAL_I2C_IsDeviceReady(&hi2c1, 0x78, 3, 100) == HAL_OK)
{
    Set_All_LED(0,255,0);
}
else
{
    Set_All_LED(255,0,0);
}

WS2812_Send();
 lastCLK = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0);
Set_All_LED(120, 0, 0);     // R G B
  WS2812_Send();
 ssd1306_Init();

ssd1306_Fill(Black);
ssd1306_UpdateScreen();

menuUpdate = 1;
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
    MX_USB_HOST_Process();

    /* USER CODE BEGIN 3 */
    Encoder_Process();
    Menu_Process();

    if(menuActive == MENU_RAINBOW)
    {
        Rainbow_Cycle(2);
    }

    HAL_Delay(2); 
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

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
