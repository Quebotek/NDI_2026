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

#ifndef NX_STM32_PHY_DRIVER_H
#define NX_STM32_PHY_DRIVER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "nx_api.h"
#include "stm32n6xx_hal.h"

/* Exported types ------------------------------------------------------------*/
typedef struct {
    UINT (*init)(void);
    UINT (*read)(UINT phy_addr, UINT reg_addr, ULONG *value);
    UINT (*write)(UINT phy_addr, UINT reg_addr, ULONG value);
    UINT (*get_link_status)(UINT *link_speed, UINT *link_mode);
} NX_STM32_PHY_Driver_t;

/* Exported constants --------------------------------------------------------*/
/* PHY Address - à modifier selon ta carte */
#ifndef PHY_ADDRESS
#define PHY_ADDRESS    0x00U
#endif

/* PHY Registers */
#define PHY_BSR         0x01U    /* Basic Status Register */
#define PHY_BCR         0x00U    /* Basic Control Register */
#define PHY_STATUS      0x1FU    /* LAN8742 PHYSCSR */

/* PHY Status bits */
#define PHY_LINKED_STATUS     ((uint32_t)0x0004)
#define PHY_FULLDUPLEX_MODE   ((uint32_t)0x0010)
#define PHY_100BTX_MODE       ((uint32_t)0x0008)
#define PHY_AUTONEGO_DONE     ((uint32_t)0x1000)

/* Exported macro ------------------------------------------------------------*/
/* Exported functions prototypes ---------------------------------------------*/
UINT nx_stm32_phy_initialize(void);
UINT nx_stm32_phy_read(UINT phy_addr, UINT reg_addr, ULONG *value);
UINT nx_stm32_phy_write(UINT phy_addr, UINT reg_addr, ULONG value);
UINT nx_stm32_phy_get_link_status(UINT *link_speed, UINT *link_mode);

#ifdef __cplusplus
}
#endif

#endif /* NX_STM32_PHY_DRIVER_H */
