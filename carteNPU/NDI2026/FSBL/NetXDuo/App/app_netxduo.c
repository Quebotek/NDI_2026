/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    app_netxduo.c
  * @brief   NetXDuo applicative file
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
#include "app_netxduo.h"

/* USER CODE BEGIN Includes */
#include "nxd_dhcp_client.h"
#include "nx_icmp.h"
#include "nx_stm32_eth_driver.h"
#include "nx_stm32_phy_driver.h"
#include "main.h"
#include "network.h"
#include "sensors.h"
#include "../../../TCP_Protocol/tcp_protocol.h"
#include "app_threadx.h"
#include <stdio.h>

/* Définitions pour l'initialisation NetX Duo */
#define NX_APP_PACKET_POOL_SIZE     (20 * 1024)  /* 20KB - doit tenir dans NX_APP_MEM_POOL_SIZE (30KB) */
#define NX_IP_INSTANCE_THREAD_SIZE  (2 * 1024)
#define NX_APP_INSTANCE_PRIORITY    2
#define NX_APP_DEFAULT_IP_ADDRESS   IP_ADDRESS(0, 0, 0, 0)
#define NX_APP_DEFAULT_NET_MASK     IP_ADDRESS(255, 255, 255, 0)
#define DEFAULT_PAYLOAD_SIZE        1536
#define DEFAULT_ARP_CACHE_SIZE      (512)

/* USER CODE END Includes */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */

/* NetX Duo Global Variables */
NX_PACKET_POOL NxAppPool;      /* Packet pool */
NX_IP          NetXDuoEthIpInstance;  /* IP instance */

/* NetX Duo Threads */
TX_THREAD      NetworkThread;   /* Thread pour DHCP + TCP + capteurs */
static ULONG   NetworkThreadStack[1024];  /* 4KB stack statique */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

/* NetX Duo Thread Entry */
static VOID Network_Thread_Entry(ULONG thread_input);

/* USER CODE END PFP */

/**
  * @brief  Application NetXDuo Initialization.
  * @param memory_ptr: memory pointer
  * @retval int
  */
UINT MX_NetXDuo_Init(VOID *memory_ptr)
{
  UINT ret = NX_SUCCESS;
  TX_BYTE_POOL *byte_pool = &nx_app_byte_pool;  /* Utilise le byte pool NX (plus grand) */
  CHAR *pointer;

  (void)memory_ptr;  /* Unused */

  /* USER CODE BEGIN MX_NetXDuo_MEM_POOL */
  printf("[NetX] Byte pool NX: %p\r\n", byte_pool);
  /* USER CODE END MX_NetXDuo_MEM_POOL */
  /* USER CODE BEGIN 0 */

  /* USER CODE END 0 */

  /* USER CODE BEGIN MX_NetXDuo_Init */
  printf("[NetX Duo] Initialisation systeme...\r\n");
  
  /* 1. Initialize NetX Duo system */
  nx_system_initialize();
  
  /* 2. Create packet pool */
  printf("[NetX] Allocation packet pool (%d bytes)...\r\n", NX_APP_PACKET_POOL_SIZE);
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, NX_APP_PACKET_POOL_SIZE, TX_NO_WAIT) != TX_SUCCESS) {
    printf("[-] Erreur byte_allocate packet pool\r\n");
    return TX_POOL_ERROR;
  }
  printf("[NetX] Packet pool alloue a %p\r\n", pointer);
  
  ret = nx_packet_pool_create(&NxAppPool, "NetXDuo App Pool", DEFAULT_PAYLOAD_SIZE,
                               pointer, NX_APP_PACKET_POOL_SIZE);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur packet_pool_create: 0x%04X\r\n", ret);
    return NX_POOL_ERROR;
  }
  printf("[NetX] Packet pool cree\r\n");
  
  /* 3. Test PHY access - scan all possible addresses */
  printf("[NetX] Scan PHY addresses...\r\n");
  for (UINT addr = 0; addr < 32; addr++) {
      ULONG phy_id = 0;
      UINT status = nx_stm32_phy_read(addr, 0x02, &phy_id);  /* PHY ID1 register */
      if (status == NX_SUCCESS && phy_id != 0 && phy_id != 0xFFFF) {
          printf("[NetX] PHY found at 0x%02X: ID=0x%04lX\r\n", addr, phy_id);
          /* Also read ID2 */
          ULONG phy_id2 = 0;
          nx_stm32_phy_read(addr, 0x03, &phy_id2);
          printf("[NetX] PHY ID2: 0x%04lX\r\n", phy_id2);
      }
  }
  
  /* 3. Create IP instance with larger stack */
  printf("[NetX] Allocation IP thread (%d bytes)...\r\n", 8192);
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, 8192, TX_NO_WAIT) != TX_SUCCESS) {
    printf("[-] Erreur byte_allocate ip_thread\r\n");
    return TX_POOL_ERROR;
  }
  printf("[NetX] IP thread alloue a %p\r\n", pointer);
  
  printf("[NetX] Creation IP instance...\r\n");
  ret = nx_ip_create(&NetXDuoEthIpInstance, "NetX Ip instance",
                     NX_APP_DEFAULT_IP_ADDRESS, NX_APP_DEFAULT_NET_MASK,
                     &NxAppPool, nx_stm32_eth_driver,
                     pointer, 8192, NX_APP_INSTANCE_PRIORITY);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur ip_create: 0x%04X\r\n", ret);
    return NX_NOT_SUCCESSFUL;
  }
  printf("[NetX] IP instance creee\r\n");
  
  /* 4. Enable ARP */
  if (tx_byte_allocate(byte_pool, (VOID **) &pointer, DEFAULT_ARP_CACHE_SIZE, TX_NO_WAIT) != TX_SUCCESS) {
    printf("[-] Erreur byte_allocate arp\r\n");
    return TX_POOL_ERROR;
  }
  ret = nx_arp_enable(&NetXDuoEthIpInstance, (VOID *)pointer, DEFAULT_ARP_CACHE_SIZE);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur arp_enable: 0x%04X\r\n", ret);
    return NX_NOT_SUCCESSFUL;
  }
  printf("[NetX] ARP active\r\n");
  
  /* 5. Enable ICMP (la carte repond au ping) */
  ret = nx_icmp_enable(&NetXDuoEthIpInstance);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur icmp_enable: 0x%04X\r\n", ret);
    return NX_NOT_SUCCESSFUL;
  }
  printf("[NetX] ICMP active\r\n");
  
  /* 6. Enable TCP */
  ret = nx_tcp_enable(&NetXDuoEthIpInstance);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur tcp_enable: 0x%04X\r\n", ret);
    return NX_NOT_SUCCESSFUL;
  }
  printf("[NetX] TCP active\r\n");
  
  /* 7. Enable UDP (requis pour DHCP) */
  ret = nx_udp_enable(&NetXDuoEthIpInstance);
  if (ret != NX_SUCCESS) {
    printf("[-] Erreur udp_enable: 0x%04X\r\n", ret);
    return NX_NOT_SUCCESSFUL;
  }
  printf("[NetX] UDP active\r\n");
  
  printf("[NetX Duo] Initialisation completee\r\n");
  
  /* Create Network Thread */
  if (tx_thread_create(&NetworkThread, "Network Thread",
                       Network_Thread_Entry, 0,
                       NetworkThreadStack, sizeof(NetworkThreadStack),
                       10, 10, TX_NO_TIME_SLICE, TX_AUTO_START) != TX_SUCCESS) {
    printf("[NetX] Erreur creation thread!\r\n");
    return NX_NOT_SUCCESSFUL;
  }
  
  printf("[NetX] Thread cree et demarre\r\n");
  /* USER CODE END MX_NetXDuo_Init */

  return ret;
}

/* USER CODE BEGIN 1 */

/* NetX Duo Thread Entry - Initialize Network Module */
static VOID Network_Thread_Entry(ULONG thread_input)
{
    printf("[NetX] Thread demarrage...\r\n");
    
    /* Wait a bit for PHY to initialize */
    tx_thread_sleep(2 * NX_IP_PERIODIC_RATE);  /* 2 seconds */
    
    printf("[NetX] Link initializing...\r\n");
    
    /* Initialize Network module (DHCP thread) */
    Network_Init();
    TCP_Init();
    Sensors_Init();
    
    /* Wait forever - Network module handles everything */
    while (1) {
        tx_thread_sleep(60 * NX_IP_PERIODIC_RATE);  /* 60 seconds */
    }
}

/* USER CODE END 1 */
