/**
 ******************************************************************************
 * @file    nx_eth_phy.h
 * @brief   Ethernet PHY driver header for NetX Duo
 ******************************************************************************
 */

#ifndef NX_ETH_PHY_H
#define NX_ETH_PHY_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "nx_api.h"
#include "stm32n6xx_hal.h"

/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/

/* PHY status codes */
#define ETH_PHY_STATUS_OK                   ((UINT)0x00)
#define ETH_PHY_STATUS_ERROR                ((UINT)0x01)
#define ETH_PHY_STATUS_LINK_DOWN            ((UINT)0x00)
#define ETH_PHY_STATUS_10MBITS_HALFDUPLEX   ((UINT)0x01)
#define ETH_PHY_STATUS_10MBITS_FULLDUPLEX   ((UINT)0x02)
#define ETH_PHY_STATUS_100MBITS_HALFDUPLEX  ((UINT)0x03)
#define ETH_PHY_STATUS_100MBITS_FULLDUPLEX  ((UINT)0x04)
#define ETH_PHY_STATUS_1000MBITS_HALFDUPLEX ((UINT)0x05)
#define ETH_PHY_STATUS_1000MBITS_FULLDUPLEX ((UINT)0x06)

/* Exported macro ------------------------------------------------------------*/
/* Exported functions prototypes ---------------------------------------------*/

UINT nx_eth_phy_init(void);
UINT nx_eth_phy_get_link_state(void);
UINT nx_eth_phy_read(uint32_t DeviceAddr, uint32_t RegAddr, uint32_t *pRegVal);
UINT nx_eth_phy_write(uint32_t DeviceAddr, uint32_t RegAddr, uint32_t RegVal);

#ifdef __cplusplus
}
#endif

#endif /* NX_ETH_PHY_H */
