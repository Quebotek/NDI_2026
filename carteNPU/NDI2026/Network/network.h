/**
 * @file network.h
 * @brief Gestion réseau : DHCP (NetX Duo)
 */

#ifndef __NETWORK_H__
#define __NETWORK_H__

#include <stdint.h>
#include <stdbool.h>

/* Configuration */
#define DHCP_TIMEOUT_MS     10000          /* Timeout DHCP */

/* Callbacks */
typedef void (*IP_AssignCallback_t)(uint8_t ip[4]);

/* Interface publique */
void Network_Init(void);
bool Network_IsConnected(void);
void Network_GetIP(uint8_t ip[4]);
void Network_RegisterCallbacks(IP_AssignCallback_t ip_cb);

/* Debug */
void Network_PrintStatus(void);

#endif /* __NETWORK_H__ */
