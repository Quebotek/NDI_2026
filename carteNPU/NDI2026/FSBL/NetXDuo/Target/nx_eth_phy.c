/**
 ******************************************************************************
 * @file    nx_eth_phy.c
 * @brief   Ethernet PHY driver for NetX Duo
 ******************************************************************************
 */

/* Includes ------------------------------------------------------------------*/
#include "nx_api.h"
#include "stm32n6xx_hal.h"
#include "nx_stm32_phy_driver.h"
#include "nx_eth_phy.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
#define PHY_RESET_TIMEOUT     500U
#define PHY_LINK_TIMEOUT      3000U

/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
extern ETH_HandleTypeDef heth1;

/* Private function prototypes -----------------------------------------------*/
/* Exported functions --------------------------------------------------------*/

/**
 * @brief  Initialize the Ethernet PHY
 * @retval ETH_PHY_STATUS_OK or error code
 */
UINT nx_eth_phy_init(void)
{
    ULONG phy_id = 0;
    UINT status;
    
    /* Reset PHY */
    status = nx_stm32_phy_write(PHY_ADDRESS, PHY_BCR, 0x8000);
    if (status != NX_SUCCESS) {
        return ETH_PHY_STATUS_ERROR;
    }
    
    /* Wait for reset to complete */
    ULONG tickstart = HAL_GetTick();
    while (HAL_GetTick() - tickstart < PHY_RESET_TIMEOUT) {
        status = nx_stm32_phy_read(PHY_ADDRESS, PHY_BCR, &phy_id);
        if (status == NX_SUCCESS && (phy_id & 0x8000) == 0) {
            break;  /* Reset complete */
        }
        tx_thread_sleep(1);
    }
    
    /* Check if PHY is responsive */
    status = nx_stm32_phy_read(PHY_ADDRESS, PHY_BSR, &phy_id);
    if (status != NX_SUCCESS) {
        return ETH_PHY_STATUS_ERROR;
    }
    
    return ETH_PHY_STATUS_OK;
}

/**
 * @brief  Get Ethernet PHY link state
 * @retval ETH_PHY_STATUS_LINK_DOWN or link speed/duplex status
 */
UINT nx_eth_phy_get_link_state(void)
{
    UINT link_speed = 0;
    UINT link_mode = 0;
    
    if (nx_stm32_phy_get_link_status(&link_speed, &link_mode) != NX_SUCCESS) {
        return ETH_PHY_STATUS_LINK_DOWN;
    }
    
    /* Return link status based on speed and duplex */
    if (link_speed == 1000 && link_mode == 1) {
        return ETH_PHY_STATUS_1000MBITS_FULLDUPLEX;
    } else if (link_speed == 1000 && link_mode == 0) {
        return ETH_PHY_STATUS_1000MBITS_HALFDUPLEX;
    } else if (link_speed == 100 && link_mode == 1) {
        return ETH_PHY_STATUS_100MBITS_FULLDUPLEX;
    } else if (link_speed == 100 && link_mode == 0) {
        return ETH_PHY_STATUS_100MBITS_HALFDUPLEX;
    } else if (link_speed == 10 && link_mode == 1) {
        return ETH_PHY_STATUS_10MBITS_FULLDUPLEX;
    } else if (link_speed == 10 && link_mode == 0) {
        return ETH_PHY_STATUS_10MBITS_HALFDUPLEX;
    }
    
    return ETH_PHY_STATUS_LINK_DOWN;
}

/**
 * @brief  Read PHY register
 * @param  DeviceAddr: PHY address
 * @param  RegAddr: Register address
 * @param  pRegVal: Pointer to read value
 * @retval UINT status
 */
UINT nx_eth_phy_read(uint32_t DeviceAddr, uint32_t RegAddr, uint32_t *pRegVal)
{
    return nx_stm32_phy_read(DeviceAddr, RegAddr, (ULONG *)pRegVal);
}

/**
 * @brief  Write to PHY register
 * @param  DeviceAddr: PHY address
 * @param  RegAddr: Register address
 * @param  RegVal: Value to write
 * @retval UINT status
 */
UINT nx_eth_phy_write(uint32_t DeviceAddr, uint32_t RegAddr, uint32_t RegVal)
{
    return nx_stm32_phy_write(DeviceAddr, RegAddr, (ULONG)RegVal);
}
