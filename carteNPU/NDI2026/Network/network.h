/**
 * @file network.h
 * @brief Gestion réseau : DHCP + Ping (NetX Duo)
 */

#ifndef __NETWORK_H__
#define __NETWORK_H__

#include <stdint.h>
#include <stdbool.h>

/* Configuration */
#define PING_TARGET         "8.8.8.8"      /* Google DNS */
#define PING_DELAY_MS       5000           /* Ping toutes les 5s */
#define DHCP_TIMEOUT_MS     10000          /* Timeout DHCP */

/* Callbacks */
typedef void (*IP_AssignCallback_t)(uint8_t ip[4]);
typedef void (*Ping_ResultCallback_t)(uint32_t rtt_ms, bool success);

/* Interface publique */
void Network_Init(void);
bool Network_IsConnected(void);
void Network_GetIP(uint8_t ip[4]);
void Network_RegisterCallbacks(IP_AssignCallback_t ip_cb, 
                                Ping_ResultCallback_t ping_cb);

/* Debug */
void Network_PrintStatus(void);

#endif /* __NETWORK_H__ */
