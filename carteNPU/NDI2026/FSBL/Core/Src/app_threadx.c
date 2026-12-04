/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    app_threadx.c
  * @author  MCD Application Team
  * @brief   ThreadX applicative file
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
#include "app_threadx.h"

/* USER CODE BEGIN Includes */
#include "app_netxduo.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
extern TX_BYTE_POOL tx_app_byte_pool;  /* Défini dans app_azure_rtos.c */
static TX_THREAD InitThread;
static ULONG InitThreadStack[1024];

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */
static VOID Init_Thread_Entry(ULONG thread_input);

/* USER CODE END PFP */

/**
  * @brief  Application ThreadX Initialization.
  * @param memory_ptr: memory pointer (unused - on utilise tx_app_byte_pool directement)
  * @retval int
  */
UINT App_ThreadX_Init(VOID *memory_ptr)
{
  UINT ret = TX_SUCCESS;
  (void)memory_ptr;  /* Unused */
  
  /* USER CODE BEGIN App_ThreadX_MEM_POOL */

  /* USER CODE END App_ThreadX_MEM_POOL */
  /* USER CODE BEGIN App_ThreadX_Init */
  
  printf("[ThreadX] Init avec tx_app_byte_pool: %p\r\n", &tx_app_byte_pool);
  fflush(stdout);
  
  /* Créer un thread d'initialisation qui s'exécutera APRÈS tx_kernel_enter() */
  if (tx_thread_create(&InitThread, "Init Thread",
                       Init_Thread_Entry, 0,
                       InitThreadStack, sizeof(InitThreadStack),
                       10, 10, TX_NO_TIME_SLICE, TX_AUTO_START) != TX_SUCCESS) {
    printf("[-] Erreur creation Init Thread\r\n");
    return TX_THREAD_ERROR;
  }
  printf("[ThreadX] Init Thread cree\r\n");
  fflush(stdout);
  /* USER CODE END App_ThreadX_Init */

  return ret;
}

/* Thread d'initialisation - exécuté APRÈS le démarrage du kernel */
static VOID Init_Thread_Entry(ULONG thread_input)
{
  printf("[Init] Thread demarrage...\r\n");
  fflush(stdout);
  
  /* Initialiser NetX Duo maintenant que le kernel est démarré */
  if (MX_NetXDuo_Init((VOID*)&nx_app_byte_pool) != NX_SUCCESS) {
    printf("[-] Erreur MX_NetXDuo_Init\r\n");
    return;
  }
  
  printf("[Init] Initialisation terminee\r\n");
  fflush(stdout);
  
  /* Loop forever */
  while (1) {
    tx_thread_sleep(60 * NX_IP_PERIODIC_RATE);
  }
}

  /**
  * @brief  Function that implements the kernel's initialization.
  * @param  None
  * @retval None
  */
void MX_ThreadX_Init(void)
{
  /* USER CODE BEGIN Before_Kernel_Start */

  /* USER CODE END Before_Kernel_Start */

  tx_kernel_enter();

  /* USER CODE BEGIN Kernel_Start_Error */

  /* USER CODE END Kernel_Start_Error */
}

/* USER CODE BEGIN 1 */

/* USER CODE END 1 */
