/**
 * @file network_netxduo.c
 * @brief Gestion réseau : DHCP + Ping avec NetX Duo
 */

#include "network.h"
#include "main.h"
#include "app_threadx.h"
#include "nxd_dhcp_client.h"
#include <stdio.h>
#include <string.h>

/* ==================== CONFIGURATION ==================== */
#define PING_DELAY_TICKS            (5 * NX_IP_PERIODIC_RATE)
#define DHCP_TIMEOUT_TICKS          (30 * NX_IP_PERIODIC_RATE)

/* ==================== VARIABLES GLOBALES ==================== */
extern NX_IP NetXDuoEthIpInstance;
extern NX_PACKET_POOL NxAppPool;

static volatile bool connected = false;
static ULONG ip_address = 0;
static ULONG net_mask = 0;

/* DHCP Client */
static NX_DHCP dhcp_client;
static TX_THREAD dhcp_thread;
static ULONG dhcp_thread_stack[1024];  /* 4KB */

/* Ping */
static TX_THREAD ping_thread;
static ULONG ping_thread_stack[1024];  /* 4KB */

/* Callbacks */
static IP_AssignCallback_t ip_callback = NULL;
static Ping_ResultCallback_t ping_callback = NULL;

/* ==================== INTERFACE PUBLIQUE ==================== */
void Network_GetIP(uint8_t ip[4]) {
    if (connected) {
        ip[0] = (ip_address >> 24) & 0xFF;
        ip[1] = (ip_address >> 16) & 0xFF;
        ip[2] = (ip_address >> 8) & 0xFF;
        ip[3] = ip_address & 0xFF;
    } else {
        ip[0] = ip[1] = ip[2] = ip[3] = 0;
    }
}

bool Network_IsConnected(void) {
    return connected;
}

void Network_RegisterCallbacks(IP_AssignCallback_t ip_cb,
                                Ping_ResultCallback_t ping_cb) {
    ip_callback = ip_cb;
    ping_callback = ping_cb;
}

void Network_PrintStatus(void) {
    printf("\r\n=== Network Status ===\r\n");
    printf("Connected: %s\r\n", connected ? "YES" : "NO");
    
    if (connected) {
        printf("IP: %d.%d.%d.%d\r\n",
               (int)((ip_address >> 24) & 0xFF),
               (int)((ip_address >> 16) & 0xFF),
               (int)((ip_address >> 8) & 0xFF),
               (int)(ip_address & 0xFF));
    }
    printf("======================\r\n\r\n");
}

/* ==================== THREAD DHCP ==================== */
static VOID dhcp_thread_entry(ULONG thread_input) {
    UINT status;
    ULONG ip = 0, mask = 0;
    
    printf("[DHCP] Thread demarre\r\n");
    
    /* Petite pause pour laisser l'IP s'initialiser */
    tx_thread_sleep(NX_IP_PERIODIC_RATE);
    
    /* Le pilote abandonne si le lien n'est pas monte au demarrage : on relance */
    ULONG link;
    while (nx_ip_interface_status_check(&NetXDuoEthIpInstance, 0, NX_IP_LINK_ENABLED,
                                        &link, NX_IP_PERIODIC_RATE) != NX_SUCCESS) {
        printf("[ETH] Pas de lien, cable branche ?\r\n");
        nx_ip_driver_direct_command(&NetXDuoEthIpInstance, NX_LINK_ENABLE, &link);
    }
    printf("[ETH] Lien actif\r\n");
    
    /* Initialise le client DHCP */
    status = nx_dhcp_create(&dhcp_client, &NetXDuoEthIpInstance, "DHCP Client");
    if (status != NX_SUCCESS) {
        printf("[-] Erreur nx_dhcp_create: 0x%04X\r\n", status);
        return;
    }
    
    printf("[DHCP] Create OK\r\n");
    
    /* Démarre le client DHCP */
    status = nx_dhcp_start(&dhcp_client);
    if (status != NX_SUCCESS) {
        printf("[-] Erreur nx_dhcp_start: 0x%04X\r\n", status);
        return;
    }
    
    printf("[DHCP] Start OK - attente IP...\r\n");
    
    /* Attend que l'IP soit assignée */
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < DHCP_TIMEOUT_TICKS * 1000 / NX_IP_PERIODIC_RATE) {
        tx_thread_sleep(NX_IP_PERIODIC_RATE);  /* 1 seconde */
        
        /* Vérifie si on a une IP */
        nx_ip_address_get(&NetXDuoEthIpInstance, &ip, &mask);
        
        if (ip != 0) {
            ip_address = ip;
            net_mask = mask;
            connected = true;
            
            printf("[+] IP obtenue: %d.%d.%d.%d\r\n",
                   (int)((ip >> 24) & 0xFF),
                   (int)((ip >> 16) & 0xFF),
                   (int)((ip >> 8) & 0xFF),
                   (int)(ip & 0xFF));
            
            Network_PrintStatus();
            
            /* Callback */
            if (ip_callback) {
                uint8_t ip_bytes[4];
                ip_bytes[0] = (ip >> 24) & 0xFF;
                ip_bytes[1] = (ip >> 16) & 0xFF;
                ip_bytes[2] = (ip >> 8) & 0xFF;
                ip_bytes[3] = ip & 0xFF;
                ip_callback(ip_bytes);
            }
            
            printf("[DHCP] Termine avec succes\r\n");
            return;
        }
    }
    
    /* Timeout */
    printf("[-] DHCP timeout!\r\n");
    nx_dhcp_stop(&dhcp_client);
}

/* ==================== PING ==================== */
static VOID ping_thread_entry(ULONG thread_input) {
    UINT status;
    ULONG server_ip;
    NX_PACKET *response_packet;
    
    printf("[PING] Demarrage thread Ping...\r\n");
    
    /* Attend d'avoir une IP */
    while (!connected) {
        tx_thread_sleep(NX_IP_PERIODIC_RATE);
    }
    
    /* IP cible : Google DNS */
    server_ip = IP_ADDRESS(8, 8, 8, 8);
    printf("[PING] Cible: 8.8.8.8\r\n");
    
    /* Boucle de ping */
    while (1) {
        if (connected) {
            /* Envoie un ping */
            uint32_t start = HAL_GetTick();
            status = nx_icmp_ping(&NetXDuoEthIpInstance, 
                                  server_ip,
                                  "PING", 4,  /* Données */
                                  &response_packet,
                                  NX_IP_PERIODIC_RATE);
            
            if (status == NX_SUCCESS) {
                uint32_t rtt = HAL_GetTick() - start;
                printf("[PING] Reponse recue en %lu ms\r\n", rtt);
                
                /* Callback */
                if (ping_callback) {
                    ping_callback(rtt, true);
                }
                
                /* Libère le packet */
                nx_packet_release(response_packet);
            } else {
                printf("[-] Ping echec: 0x%04X\r\n", status);
                
                if (ping_callback) {
                    ping_callback(0, false);
                }
            }
        }
        
        tx_thread_sleep(PING_DELAY_TICKS);
    }
}

/* ==================== INITIALISATION ==================== */
void Network_Init(void) {
    UINT status;
    
    /* Thread DHCP */
    status = tx_thread_create(&dhcp_thread, "DHCP Thread",
                              dhcp_thread_entry, 0,
                              dhcp_thread_stack, sizeof(dhcp_thread_stack),
                              10, 10, TX_NO_TIME_SLICE, TX_AUTO_START);
    if (status != TX_SUCCESS) {
        printf("[-] Erreur creation thread DHCP: 0x%04X\r\n", status);
        return;
    }
    
    /* Thread Ping */
    status = tx_thread_create(&ping_thread, "PING Thread",
                              ping_thread_entry, 0,
                              ping_thread_stack, sizeof(ping_thread_stack),
                              12, 12, TX_NO_TIME_SLICE, TX_AUTO_START);
    if (status != TX_SUCCESS) {
        printf("[-] Erreur creation thread PING: 0x%04X\r\n", status);
        return;
    }
    
    printf("[NETWORK] Initialise (NetX Duo)\r\n");
}
