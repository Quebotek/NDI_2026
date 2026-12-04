/**
 * @file network.c
 * @brief Gestion réseau : DHCP + Ping avec LwIP
 */

#include "network.h"
#include "main.h"
#include "lwip/dhcp.h"
#include "lwip/netif.h"
#include "lwip/api.h"
#include "lwip/icmp.h"
#include "netif/etharp.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>

/* ==================== VARIABLES ==================== */
extern struct netif gnetif;  /* Défini par LwIP (dans lwip.c généré par CubeMX) */

static volatile bool connected = false;
static uint8_t ip_address[4] = {0};

/* Callbacks */
static IP_AssignCallback_t ip_callback = NULL;
static Ping_ResultCallback_t ping_callback = NULL;

/* ==================== OBTENIR IP ==================== */
void Network_GetIP(uint8_t ip[4]) {
    if (connected) {
        ip[0] = ip4_addr1(&gnetif.ip_addr);
        ip[1] = ip4_addr2(&gnetif.ip_addr);
        ip[2] = ip4_addr3(&gnetif.ip_addr);
        ip[3] = ip4_addr4(&gnetif.ip_addr);
    } else {
        ip[0] = ip[1] = ip[2] = ip[3] = 0;
    }
}

bool Network_IsConnected(void) {
    return connected;
}

/* ==================== CALLBACKS ==================== */
void Network_RegisterCallbacks(IP_AssignCallback_t ip_cb,
                                Ping_ResultCallback_t ping_cb) {
    ip_callback = ip_cb;
    ping_callback = ping_cb;
}

/* ==================== DEBUG ==================== */
void Network_PrintStatus(void) {
    printf("\r\n=== Network Status ===\r\n");
    printf("Connected: %s\r\n", connected ? "YES" : "NO");
    
    if (connected) {
        printf("IP: %d.%d.%d.%d\r\n", 
               ip4_addr1(&gnetif.ip_addr),
               ip4_addr2(&gnetif.ip_addr),
               ip4_addr3(&gnetif.ip_addr),
               ip4_addr4(&gnetif.ip_addr));
        
        printf("Netmask: %d.%d.%d.%d\r\n",
               ip4_addr1(&gnetif.netmask),
               ip4_addr2(&gnetif.netmask),
               ip4_addr3(&gnetif.netmask),
               ip4_addr4(&gnetif.netmask));
        
        printf("Gateway: %d.%d.%d.%d\r\n",
               ip4_addr1(&gnetif.gw),
               ip4_addr2(&gnetif.gw),
               ip4_addr3(&gnetif.gw),
               ip4_addr4(&gnetif.gw));
    }
    printf("======================\r\n\r\n");
}

/* ==================== THREAD DHCP ==================== */
static void dhcp_task(void* pvParameters) {
    err_t err;
    uint32_t start_time = HAL_GetTick();
    
    printf("[DHCP] Démarrage...\r\n");
    
    /* Démarre le client DHCP */
    err = dhcp_start(&gnetif);
    if (err != ERR_OK) {
        printf("[-] Erreur dhcp_start: %d\r\n", err);
        osDelay(pdMS_TO_TICKS(5000));
        return;
    }
    
    /* Attend l'adresse IP */
    while ((gnetif.ip_addr.addr == 0) && 
           (HAL_GetTick() - start_time < DHCP_TIMEOUT_MS)) {
        osDelay(pdMS_TO_TICKS(500));
        printf("[DHCP] Attente IP...\r\n");
    }
    
    /* Vérifie si on a une IP */
    if (gnetif.ip_addr.addr != 0) {
        connected = true;
        
        /* Récupère l'IP */
        Network_GetIP(ip_address);
        printf("[+] IP obtenue: %d.%d.%d.%d\r\n",
               ip_address[0], ip_address[1],
               ip_address[2], ip_address[3]);
        
        /* Callback */
        if (ip_callback) {
            ip_callback(ip_address);
        }
        
        /* Affiche le status complet */
        Network_PrintStatus();
        
    } else {
        printf("[-] DHCP timeout!\r\n");
        dhcp_stop(&gnetif);
        osDelay(pdMS_TO_TICKS(2000));
        
        /* Redémarre */
        NVIC_SystemReset();
    }
}

/* ==================== PING ==================== */
static uint32_t ping_seq = 0;
static uint16_t ping_id = 0x1234;

/* Calcule le checksum ICMP */
static uint16_t icmp_checksum(uint16_t *buffer, uint16_t size) {
    uint32_t sum = 0;
    uint16_t i;
    
    for (i = 0; i < size - 1; i += 2) {
        sum += buffer[i];
    }
    
    if (size % 2) {
        sum += ((uint8_t *)buffer)[size - 1];
    }
    
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    
    return (uint16_t)(~sum);
}

/* Envoie un ping */
static err_t send_ping(struct raw_pcb *pcb, ip_addr_t *addr) {
    struct pbuf *p;
    struct icmp_echo_hdr *iecho;
    uint16_t ping_data_len = 32;
    uint16_t ping_len = sizeof(struct icmp_echo_hdr) + ping_data_len;
    
    /* Alloue le buffer */
    p = pbuf_alloc(PBUF_IP, ping_len, PBUF_RAM);
    if (!p) {
        return ERR_MEM;
    }
    
    /* Vérifie que le buffer est contigu */
    if (p->len != ping_len) {
        pbuf_free(p);
        return ERR_BUF;
    }
    
    /* Remplit l'header ICMP */
    iecho = (struct icmp_echo_hdr *)p->payload;
    iecho->type = ICMP_ECHO;
    iecho->code = 0;
    iecho->chksum = 0;
    iecho->id = htons(ping_id);
    iecho->seqno = htons(++ping_seq);
    
    /* Remplit les données avec un timestamp */
    uint32_t *data = (uint32_t *)(iecho + 1);
    *data = HAL_GetTick();
    
    /* Calcule le checksum */
    iecho->chksum = 0;
    iecho->chksum = icmp_checksum((uint16_t *)iecho, ping_len);
    
    /* Envoie */
    err_t err = raw_sendto(pcb, p, addr);
    pbuf_free(p);
    
    return err;
}

/* Reçoit la réponse au ping */
static u8_t ping_recv(void *arg, struct raw_pcb *pcb, struct pbuf *p, 
                      const ip_addr_t *addr) {
    struct icmp_echo_hdr *iecho;
    uint32_t rtt_ms;
    
    /* Vérifie que c'est une réponse */
    if (pbuf_header(p, -PBUF_IP_HLEN)) {
        return 0;  /* Pas un paquet IP valide */
    }
    
    iecho = (struct icmp_echo_hdr *)p->payload;
    
    /* Vérifie que c'est notre réponse */
    if ((iecho->type == ICMP_ER) && 
        (iecho->id == htons(ping_id)) &&
        (iecho->seqno == htons(ping_seq))) {
        
        /* Calcule le RTT */
        uint32_t *timestamp = (uint32_t *)(iecho + 1);
        rtt_ms = HAL_GetTick() - *timestamp;
        
        printf("[PING] Réponse de %d.%d.%d.%d: time=%lu ms\r\n",
               ip4_addr1(addr), ip4_addr2(addr),
               ip4_addr3(addr), ip4_addr4(addr),
               rtt_ms);
        
        /* Callback */
        if (ping_callback) {
            ping_callback(rtt_ms, true);
        }
        
        pbuf_free(p);
        return 1;  /* Paquet consommé */
    }
    
    return 0;  /* Pas notre paquet */
}

/* Thread Ping */
static void ping_task(void* pvParameters) {
    struct raw_pcb *pcb;
    ip_addr_t ping_target;
    err_t err;
    
    printf("[PING] Démarrage thread Ping...\r\n");
    
    /* Attend d'avoir une IP */
    while (!connected) {
        osDelay(pdMS_TO_TICKS(1000));
    }
    
    /* Résout le DNS */
    printf("[PING] Résolution DNS de %s...\r\n", PING_TARGET);
    err = netdb_gethostbyname(PING_TARGET, &ping_target);
    
    if (err != ERR_OK) {
        /* Si DNS échoue, utilise une IP directe */
        IP4_ADDR(&ping_target, 8, 8, 8, 8);
        printf("[PING] DNS échec, utilise 8.8.8.8\r\n");
    }
    
    /* Crée le PCB RAW pour ICMP */
    pcb = raw_new(IP_PROTO_ICMP);
    if (!pcb) {
        printf("[-] Erreur raw_new\r\n");
        return;
    }
    
    /* Enregistre le callback de réception */
    raw_recv(pcb, ping_recv, NULL);
    raw_bind(pcb, IP_ADDR_ANY);
    
    /* Boucle de ping */
    while (1) {
        if (connected) {
            err = send_ping(pcb, &ping_target);
            
            if (err == ERR_OK) {
                printf("[PING] Envoyé à %d.%d.%d.%d\r\n",
                       ip4_addr1(&ping_target),
                       ip4_addr2(&ping_target),
                       ip4_addr3(&ping_target),
                       ip4_addr4(&ping_target));
            } else {
                printf("[-] Erreur send_ping: %d\r\n", err);
            }
        }
        
        osDelay(pdMS_TO_TICKS(PING_DELAY_MS));
    }
}

/* ==================== INITIALISATION ==================== */
void Network_Init(void) {
    osThreadAttr_t attr;
    
    /* Thread DHCP */
    attr.name = "DHCP";
    attr.attr_bits = 0;
    attr.cb_mem = NULL;
    attr.cb_size = 0;
    attr.stack_mem = NULL;
    attr.stack_size = 1024 * 4;  /* 4 Ko */
    attr.priority = osPriorityNormal;
    
    if (osThreadNew(dhcp_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread DHCP\r\n");
    }
    
    /* Thread Ping */
    attr.name = "PING";
    attr.stack_size = 1024 * 4;  /* 4 Ko */
    attr.priority = osPriorityLow;
    
    if (osThreadNew(ping_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread PING\r\n");
    }
    
    printf("[NETWORK] Initialisé\r\n");
}
