/**
 * @file tcp_protocol.c
 * @brief Implémentation du protocole Reverse TCP avec FreeRTOS
 */

#include "tcp_protocol.h"
#include "main.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "cmsis_os2.h"
#include <string.h>
#include <stdio.h>

/* ==================== CONFIGURATION ==================== */
#define SERVER_IP           "ton.vps.ip.ici"     /* À modifier */
#define SERVER_PORT         5000
#define RECONNECT_DELAY_MS  5000
#define KEEPALIVE_DELAY_MS  30000
#define RX_BUFFER_SIZE      1024

/* ==================== VARIABLES ==================== */
static int client_socket = -1;
static volatile bool connected = false;
static uint8_t rx_buffer[RX_BUFFER_SIZE];
static uint16_t rx_index = 0;

/* Callbacks */
static CmdInferCallback_t cb_infer = NULL;
static CmdConfigCallback_t cb_config = NULL;
static CmdCalibrateCallback_t cb_calibrate = NULL;

/* ==================== CRC16-CCITT ==================== */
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
    if (!connected || client_socket < 0) {
        return;
    }
    
    uint8_t buffer[PROTO_HEADER_SIZE + PROTO_MAX_PAYLOAD + PROTO_CRC_SIZE];
    uint16_t idx = 0;
    
    /* Magic */
    buffer[idx++] = PROTO_MAGIC_0;
    buffer[idx++] = PROTO_MAGIC_1;
    
    /* Type */
    buffer[idx++] = type;
    
    /* Length (big-endian) */
    buffer[idx++] = (length >> 8) & 0xFF;
    buffer[idx++] = length & 0xFF;
    
    /* Payload */
    if (payload && length > 0) {
        memcpy(&buffer[idx], payload, length);
        idx += length;
    }
    
    /* CRC */
    uint16_t crc = crc16_calc(buffer, idx);
    buffer[idx++] = (crc >> 8) & 0xFF;
    buffer[idx++] = crc & 0xFF;
    
    /* Envoi */
    int ret = lwip_send(client_socket, buffer, idx, 0);
    if (ret < 0) {
        printf("[-] Erreur envoi: %d\r\n", ret);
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
            /* Rien, juste pour garder la connexion */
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
static bool parse_message(void) {
    if (rx_index < PROTO_HEADER_SIZE + PROTO_CRC_SIZE) {
        return false;
    }
    
    /* Vérifie magic */
    if (rx_buffer[0] != PROTO_MAGIC_0 || rx_buffer[1] != PROTO_MAGIC_1) {
        printf("[-] Magic invalid\r\n");
        memmove(rx_buffer, &rx_buffer[1], rx_index - 1);
        rx_index--;
        return false;
    }
    
    /* Lit longueur */
    uint16_t length = ((uint16_t)rx_buffer[3] << 8) | rx_buffer[4];
    uint16_t total_len = PROTO_HEADER_SIZE + length + PROTO_CRC_SIZE;
    
    if (rx_index < total_len) {
        return false;  /* Pas complet */
    }
    
    /* Vérifie CRC */
    uint16_t crc_received = ((uint16_t)rx_buffer[5 + length] << 8) | 
                             rx_buffer[5 + length + 1];
    uint16_t crc_calc = crc16_calc(rx_buffer, 5 + length);
    
    if (crc_received != crc_calc) {
        printf("[-] CRC error: reçu=%04X, calculé=%04X\r\n", crc_received, crc_calc);
        rx_index = 0;
        return false;
    }
    
    /* Message valide */
    Message_t msg;
    msg.type = rx_buffer[2];
    msg.length = length;
    if (length > 0 && length <= PROTO_MAX_PAYLOAD) {
        memcpy(msg.payload, &rx_buffer[5], length);
    }
    
    /* Décale buffer */
    if (total_len < rx_index) {
        memmove(rx_buffer, &rx_buffer[total_len], rx_index - total_len);
    }
    rx_index -= total_len;
    
    /* Traite */
    process_command(&msg);
    return true;
}

/* ==================== THREAD TCP CLIENT ==================== */
static void tcp_client_task(void* pvParameters) {
    struct sockaddr_in server_addr;
    struct hostent *server;
    
    printf("[TCP] Démarrage thread TCP...\r\n");
    
    while (1) {
        /* Création socket */
        client_socket = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (client_socket < 0) {
            printf("[-] Erreur socket\r\n");
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        /* Résolution DNS */
        server = lwip_gethostbyname(SERVER_IP);
        if (server == NULL) {
            printf("[-] Erreur DNS: %s\r\n", SERVER_IP);
            lwip_close(client_socket);
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        /* Configuration adresse */
        memset(&server_addr, 0, sizeof(server_addr));
        server_addr.sin_family = AF_INET;
        server_addr.sin_port = htons(SERVER_PORT);
        memcpy(&server_addr.sin_addr, server->h_addr, server->h_length);
        
        /* Connexion */
        printf("[>] Connexion à %s:%d...\r\n", SERVER_IP, SERVER_PORT);
        if (lwip_connect(client_socket, (struct sockaddr*)&server_addr, 
                         sizeof(server_addr)) < 0) {
            printf("[-] Échec connexion\r\n");
            lwip_close(client_socket);
            osDelay(pdMS_TO_TICKS(RECONNECT_DELAY_MS));
            continue;
        }
        
        printf("[+] Connecté au serveur!\r\n");
        connected = true;
        rx_index = 0;
        
        /* Boucle réception */
        while (connected) {
            int ret = lwip_recv(client_socket, rx_buffer + rx_index, 
                                RX_BUFFER_SIZE - rx_index, 0);
            
            if (ret <= 0) {
                printf("[-] Déconnecté\r\n");
                connected = false;
                lwip_close(client_socket);
                break;
            }
            
            rx_index += ret;
            
            /* Traite tous les messages dans le buffer */
            while (parse_message());
        }
    }
}

/* ==================== THREAD KEEPALIVE ==================== */
static void keepalive_task(void* pvParameters) {
    printf("[KEEPALIVE] Démarrage...\r\n");
    
    while (1) {
        if (connected && client_socket >= 0) {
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
    attr.stack_size = 2048 * 4;  /* 8 Ko */
    attr.priority = osPriorityNormal;
    
    if (osThreadNew(tcp_client_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread TCP\r\n");
    }
    
    /* Thread Keepalive */
    attr.name = "KEEPALIVE";
    attr.stack_size = 512 * 4;  /* 2 Ko */
    attr.priority = osPriorityLow;
    
    if (osThreadNew(keepalive_task, NULL, &attr) == NULL) {
        printf("[-] Erreur création thread Keepalive\r\n");
    }
    
    printf("[TCP] Initialisé\r\n");
}
