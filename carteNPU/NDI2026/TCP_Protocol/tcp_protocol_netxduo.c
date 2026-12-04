/**
 * @file tcp_protocol_netxduo.c
 * @brief Protocole Reverse TCP avec NetX Duo
 */

#include "tcp_protocol.h"
#include "main.h"
#include "nxd_tcp_client.h"
#include "nxd_dns.h"
#include "cmsis_os2.h"
#include <stdio.h>
#include <string.h>

/* ==================== CONFIGURATION ==================== */
#define SERVER_IP_STRING      "192.168.1.100"    /* À modifier : IP de ton VPS */
#define SERVER_PORT           5000
#define RECONNECT_DELAY_MS    5000
#define KEEPALIVE_DELAY_MS    30000
#define RX_BUFFER_SIZE        512

/* ==================== VARIABLES ==================== */
/* USER CODE BEGIN EXTERNS */
extern NX_IP NetXDuoEthIpInstance;    /* Défini dans app_netxduo.c */
extern NX_PACKET_POOL NxAppPool;      /* Packet pool */
/* USER CODE END EXTERNS */

/* Compatibilité avec les anciens noms */
#define nx_ip NetXDuoEthIpInstance
#define pool_0 NxAppPool

static NX_TCP_CLIENT tcp_client;
static NX_TCP_SOCKET *socket_ptr = NULL;
static volatile bool connected = false;

static uint8_t rx_buffer[RX_BUFFER_SIZE];
static uint16_t rx_index = 0;

/* Callbacks */
static CmdInferCallback_t cb_infer = NULL;
static CmdConfigCallback_t cb_config = NULL;
static CmdCalibrateCallback_t cb_calibrate = NULL;

/* ==================== CRC16 ==================== */
static uint16_t crc16_calc(const uint8_t* data, uint16_t len) {
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0x8408 : (crc >> 1);
        }
    }
    return crc;
}

/* ==================== ENVOI MESSAGE ==================== */
static void send_message(uint8_t type, const uint8_t* payload, uint16_t length) {
    if (!connected || socket_ptr == NULL) {
        return;
    }
    
    NX_PACKET *packet_ptr;
    UINT status;
    
    /* Alloue un packet */
    status = nx_tcp_packet_allocate(&pool_0, &packet_ptr, 
                                     5 + length + 2, NX_NO_WAIT);
    if (status != NX_SUCCESS) {
        printf("[-] Erreur allocation packet\r\n");
        return;
    }
    
    /* Remplit le packet */
    uint8_t *data_ptr = packet_ptr->nx_packet_prepend_ptr;
    uint16_t idx = 0;
    
    /* Magic */
    data_ptr[idx++] = PROTO_MAGIC_0;
    data_ptr[idx++] = PROTO_MAGIC_1;
    
    /* Type */
    data_ptr[idx++] = type;
    
    /* Length */
    data_ptr[idx++] = (length >> 8) & 0xFF;
    data_ptr[idx++] = length & 0xFF;
    
    /* Payload */
    if (payload && length > 0) {
        memcpy(&data_ptr[idx], payload, length);
        idx += length;
    }
    
    /* CRC */
    uint16_t crc = crc16_calc(data_ptr, idx);
    data_ptr[idx++] = (crc >> 8) & 0xFF;
    data_ptr[idx++] = crc & 0xFF;
    
    /* Ajuste le packet */
    packet_ptr->nx_packet_length = idx;
    packet_ptr->nx_packet_append_ptr = data_ptr + idx;
    
    /* Envoie */
    status = nx_tcp_client_socket_send(socket_ptr, packet_ptr, NX_WAIT_FOREVER);
    if (status != NX_SUCCESS) {
        printf("[-] Erreur envoi TCP: 0x%04X\r\n", status);
        nx_packet_release(packet_ptr);
        connected = false;
    }
}

/* ==================== INTERFACE PUBLIQUE ==================== */
void TCP_SendTelemetry(const char* json) {
    send_message(MSG_TELEMETRY, (const uint8_t*)json, strlen(json));
}

void TCP_SendStatus(const char* json) {
    send_message(MSG_STATUS, (const uint8_t*)json, strlen(json));
}

void TCP_SendError(const char* json) {
    send_message(MSG_ERROR, (const uint8_t*)json, strlen(json));
}

void TCP_RegisterCallbacks(CmdInferCallback_t infer_cb,
                           CmdConfigCallback_t config_cb,
                           CmdCalibrateCallback_t calib_cb) {
    cb_infer = infer_cb;
    cb_config = config_cb;
    cb_calibrate = calib_cb;
}

bool TCP_IsConnected(void) {
    return connected;
}

/* ==================== TRAITEMENT COMMANDES ==================== */
static void process_command(Message_t* msg) {
    switch (msg->type) {
        case MSG_CMD_KEEPALIVE:
            break;
        
        case MSG_CMD_INFER:
            printf("[>] CMD: INFER\r\n");
            if (cb_infer) cb_infer(msg->payload, msg->length);
            break;
        
        case MSG_CMD_CONFIG:
            printf("[>] CMD: CONFIG\r\n");
            if (cb_config) cb_config(msg->payload, msg->length);
            break;
        
        case MSG_CMD_CALIBRATE:
            printf("[>] CMD: CALIBRATE\r\n");
            if (cb_calibrate) cb_calibrate(msg->payload, msg->length);
            break;
        
        case MSG_CMD_REBOOT:
            printf("[>] CMD: REBOOT\r\n");
            NVIC_SystemReset();
            break;
        
        default:
            printf("[?] CMD inconnue: 0x%02X\r\n", msg->type);
            break;
    }
}

/* ==================== PARSE MESSAGE ==================== */
static bool parse_message(const uint8_t* buffer, uint16_t length) {
    if (length < PROTO_HEADER_SIZE + PROTO_CRC_SIZE) {
        return false;
    }
    
    /* Vérifie magic */
    if (buffer[0] != PROTO_MAGIC_0 || buffer[1] != PROTO_MAGIC_1) {
        printf("[-] Magic invalid\r\n");
        return false;
    }
    
    /* Lit longueur */
    uint16_t payload_length = ((uint16_t)buffer[3] << 8) | buffer[4];
    uint16_t total_len = PROTO_HEADER_SIZE + payload_length + PROTO_CRC_SIZE;
    
    if (length < total_len) {
        return false;
    }
    
    /* Vérifie CRC */
    uint16_t crc_received = ((uint16_t)buffer[5 + payload_length] << 8) | 
                             buffer[5 + payload_length + 1];
    uint16_t crc_calc = crc16_calc(buffer, 5 + payload_length);
    
    if (crc_received != crc_calc) {
        printf("[-] CRC error\r\n");
        return false;
    }
    
    /* Message valide */
    Message_t msg;
    msg.type = buffer[2];
    msg.length = payload_length;
    if (payload_length > 0 && payload_length <= PROTO_MAX_PAYLOAD) {
        memcpy(msg.payload, &buffer[5], payload_length);
    }
    
    /* Traite */
    process_command(&msg);
    return true;
}

/* ==================== CALLBACK RÉCEPTION TCP ==================== */
static void tcp_receive_callback(NX_TCP_SOCKET *socket, NX_PACKET *packet_ptr) {
    UINT status;
    ULONG bytes_received;
    
    while (packet_ptr) {
        bytes_received = packet_ptr->nx_packet_length;
        
        if (bytes_received > 0) {
            /* Copie les données */
            uint8_t *data = packet_ptr->nx_packet_prepend_ptr;
            
            for (ULONG i = 0; i < bytes_received; i++) {
                if (rx_index < RX_BUFFER_SIZE) {
                    rx_buffer[rx_index++] = data[i];
                }
            }
            
            /* Traite les messages complets */
            while (rx_index >= 7) {  /* Minimum header + CRC */
                if (!parse_message(rx_buffer, rx_index)) {
                    break;
                }
                
                /* Message traité, décale le buffer */
                uint16_t msg_len = ((uint16_t)rx_buffer[3] << 8) | rx_buffer[4];
                uint16_t total = 5 + msg_len + 2;
                
                if (total < rx_index) {
                    memmove(rx_buffer, &rx_buffer[total], rx_index - total);
                }
                rx_index -= total;
            }
        }
        
        /* Packet suivant */
        NX_PACKET *next_packet = packet_ptr->nx_packet_queue_next;
        nx_packet_release(packet_ptr);
        packet_ptr = next_packet;
    }
}

/* ==================== THREAD TCP CLIENT ==================== */
static void tcp_client_task(void* pvParameters) {
    UINT status;
    NX_DNS_HOST_BY_NAME dns_host;
    ULONG server_ip;
    
    printf("[TCP] Démarrage thread TCP (NetX Duo)...\r\n");
    
    /* Crée le client TCP */
    status = nx_tcp_client_create(&nx_ip, &tcp_client, "TCP Client");
    if (status != NX_SUCCESS) {
        printf("[-] Erreur nx_tcp_client_create: 0x%04X\r\n", status);
        osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
        return;
    }
    
    while (1) {
        /* Attend que le réseau soit prêt */
        while (!connected) {  /* connected vient du module network */
            osDelay(pdMS_TO_TICKS(1000));
        }
        
        /* Résolution DNS */
        printf("[TCP] Résolution DNS: %s\r\n", SERVER_IP_STRING);
        status = nx_dns_host_by_name_get(&nx_ip, (UCHAR*)SERVER_IP_STRING, 
                                          &server_ip, NX_WAIT_FOREVER);
        
        if (status != NX_SUCCESS) {
            printf("[-] Erreur DNS: 0x%04X\r\n", status);
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        printf("[TCP] DNS OK: %lu.%lu.%lu.%lu\r\n",
               (server_ip >> 24) & 0xFF,
               (server_ip >> 16) & 0xFF,
               (server_ip >> 8) & 0xFF,
               server_ip & 0xFF);
        
        /* Crée un socket */
        status = nx_tcp_client_socket_create(&tcp_client, NX_IP_VERSION_V4, 
                                              &socket_ptr);
        if (status != NX_SUCCESS) {
            printf("[-] Erreur socket create: 0x%04X\r\n", status);
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        /* Connecte */
        printf("[TCP] Connexion à %lu.%lu.%lu.%lu:%d...\r\n",
               (server_ip >> 24) & 0xFF,
               (server_ip >> 16) & 0xFF,
               (server_ip >> 8) & 0xFF,
               server_ip & 0xFF,
               SERVER_PORT);
        
        status = nx_tcp_client_socket_connect(socket_ptr, server_ip, 
                                               SERVER_PORT, NX_WAIT_FOREVER);
        
        if (status != NX_SUCCESS) {
            printf("[-] Échec connexion: 0x%04X\r\n", status);
            nx_tcp_client_socket_delete(socket_ptr);
            socket_ptr = NULL;
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        printf("[+] Connecté au serveur!\r\n");
        connected = true;
        rx_index = 0;
        
        /* Enregistre le callback de réception */
        nx_tcp_client_socket_receive_notify(socket_ptr, tcp_receive_callback);
        
        /* Boucle principale */
        while (connected) {
            osDelay(pdMS_TO_TICKS(100));
            
            /* Vérifie si déconnecté */
            if (socket_ptr && socket_ptr->nx_tcp_socket_state != NX_TCP_SOCKET_STATE_ESTABLISHED) {
                printf("[-] Déconnecté\r\n");
                connected = false;
                break;
            }
        }
        
        /* Nettoie */
        if (socket_ptr) {
            nx_tcp_client_socket_disconnect(socket_ptr, NX_WAIT_FOREVER);
            nx_tcp_client_socket_delete(socket_ptr);
            socket_ptr = NULL;
        }
    }
}

/* ==================== THREAD KEEPALIVE ==================== */
static void keepalive_task(void* pvParameters) {
    printf("[KEEPALIVE] Démarrage...\r\n");
    
    while (1) {
        if (connected && socket_ptr) {
            send_message(MSG_CMD_KEEPALIVE, NULL, 0);
        }
        osDelay(pdMS_TO_TICKS(KEEPALIVE_DELAY_MS));
    }
}

/* ==================== INITIALISATION ==================== */
void TCP_Init(void) {
    osThreadAttr_t attr;
    
    /* Thread TCP Client */
    attr.name = "TCP_CLIENT";
    attr.attr_bits = 0;
    attr.cb_mem = NULL;
    attr.cb_size = 0;
    attr.stack_mem = NULL;
    attr.stack_size = 4096 * 4;  /* 16 Ko */
    attr.priority = osPriorityNormal;
    
    if (osThreadNew(tcp_client_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread TCP\r\n");
    }
    
    /* Thread Keepalive */
    attr.name = "KEEPALIVE";
    attr.stack_size = 1024 * 4;  /* 4 Ko */
    attr.priority = osPriorityLow;
    
    if (osThreadNew(keepalive_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread Keepalive\r\n");
    }
    
    printf("[TCP] Initialisé (NetX Duo)\r\n");
}
