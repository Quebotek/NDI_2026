/**************************************************************************/
/*                                                                        */
/*       Copyright (c) Microsoft Corporation. All rights reserved.        */
/*                                                                        */
/*       This software is licensed under the Microsoft Software License   */
/*       Terms for Microsoft Azure RTOS. Full text of the license can be  */
/*       found in the LICENSE file at https://aka.ms/AzureRTOS_EULA       */
/*       and in the root directory of this software.                      */
/*                                                                        */
/**************************************************************************/

/* Includes ------------------------------------------------------------------*/
#include "nx_stm32_phy_driver.h"
#include "main.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
extern ETH_HandleTypeDef heth1;

/* Private function prototypes -----------------------------------------------*/
/* Private functions ---------------------------------------------------------*/

/**
 * @brief  Initialize the PHY
 * @retval UINT status
 */
UINT nx_stm32_phy_initialize(void)
{
    /* Le PHY est initialisé par le HAL ETH */
    return NX_SUCCESS;
}

/**
 * @brief  Read a PHY register
 * @param  phy_addr: PHY address
 * @param  reg_addr: Register address
 * @param  value: Pointer to read value
 * @retval UINT status
 */
UINT nx_stm32_phy_read(UINT phy_addr, UINT reg_addr, ULONG *value)
{
    uint32_t reg_value = 0;
    
    if (HAL_ETH_ReadPHYRegister(&heth1, phy_addr, reg_addr, &reg_value) != HAL_OK) {
        return NX_NOT_SUCCESSFUL;
    }
    
    *value = reg_value;
    return NX_SUCCESS;
}

/**
 * @brief  Write to a PHY register
 * @param  phy_addr: PHY address
 * @param  reg_addr: Register address
 * @param  value: Value to write
 * @retval UINT status
 */
UINT nx_stm32_phy_write(UINT phy_addr, UINT reg_addr, ULONG value)
{
    if (HAL_ETH_WritePHYRegister(&heth1, phy_addr, reg_addr, (uint32_t)value) != HAL_OK) {
        return NX_NOT_SUCCESSFUL;
    }
    
    return NX_SUCCESS;
}

/**
 * @brief  Get PHY link status
 * @param  link_speed: Pointer to link speed (10/100/1000)
 * @param  link_mode: Pointer to link mode (half/full duplex)
 * @retval UINT status
 */
UINT nx_stm32_phy_get_link_status(UINT *link_speed, UINT *link_mode)
{
    ULONG status = 0;
    
    *link_speed = 0;
    *link_mode = 0;
    
    /* Le bit de lien du BSR est latche a 0 : la 2e lecture donne l'etat actuel */
    if (nx_stm32_phy_read(PHY_ADDRESS, PHY_BSR, &status) != NX_SUCCESS ||
        nx_stm32_phy_read(PHY_ADDRESS, PHY_BSR, &status) != NX_SUCCESS ||
        (status & PHY_LINKED_STATUS) == 0) {
        return NX_NOT_SUCCESSFUL;
    }
    
    /* LAN8742 : vitesse/duplex negocies dans le registre PHYSCSR */
    if (nx_stm32_phy_read(PHY_ADDRESS, PHY_STATUS, &status) != NX_SUCCESS ||
        (status & PHY_AUTONEGO_DONE) == 0) {
        return NX_NOT_SUCCESSFUL;
    }
    
    *link_speed = (status & PHY_100BTX_MODE) ? 100 : 10;
    *link_mode = (status & PHY_FULLDUPLEX_MODE) ? 1 : 0;
    
    return NX_SUCCESS;
}
