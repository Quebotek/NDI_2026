/**
 * @file tcp_client_netxduo.c
 * @brief Client "reverse TCP" : la carte se connecte au serveur et attend ses commandes.
 *
 * Protocole et interface publique : TCP_Protocol/tcp_protocol.h
 */

#include "../../../TCP_Protocol/tcp_protocol.h"
#include "network.h"
#include "main.h"
#include "nx_api.h"
#include <stdio.h>
#include <string.h>

/* ==================== CONFIGURATION ==================== */
#define SERVER_IP           IP_ADDRESS(152, 228, 255, 198)   /* VPS */
#define SERVER_PORT         5050
#define CONNECT_TIMEOUT     (5 * NX_IP_PERIODIC_RATE)
#define RECONNECT_DELAY     (5 * NX_IP_PERIODIC_RATE)
#define SEND_TIMEOUT        (2 * NX_IP_PERIODIC_RATE)
#define KEEPALIVE_MS        30000U
#define TCP_WINDOW          2048

/* ==================== VARIABLES ==================== */
extern NX_IP NetXDuoEthIpInstance;
extern NX_PACKET_POOL NxAppPool;

static TX_THREAD tcp_thread;
static ULONG tcp_thread_stack[1024];  /* 4KB */
static NX_TCP_SOCKET tcp_socket;
static volatile bool connected = false;

static uint8_t rx_frame[PROTO_HEADER_SIZE + PROTO_MAX_PAYLOAD + PROTO_CRC_SIZE];
static uint16_t rx_len = 0;

static CmdInferCallback_t cb_infer = NULL;
static CmdConfigCallback_t cb_config = NULL;
static CmdCalibrateCallback_t cb_calibrate = NULL;

/* ==================== ENVOI ==================== */
static uint16_t crc16(const uint8_t *data, uint16_t len, uint16_t crc) {
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; i++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0x8408 : (crc >> 1);
        }
    }
    return crc;
}

/* Retourne true si le message est parti */
static bool send_message(uint8_t type, const void *payload, size_t length) {
    NX_PACKET *packet;

    if (!connected) {
        return false;
    }
    if (length > PROTO_MAX_PAYLOAD) {
        printf("[-] TCP: message trop long (%u)\r\n", (unsigned)length);
        return false;
    }

    uint8_t header[PROTO_HEADER_SIZE] = {
        PROTO_MAGIC_0, PROTO_MAGIC_1, type, (uint8_t)(length >> 8), (uint8_t)length
    };
    uint16_t crc = crc16(header, sizeof(header), 0xFFFF);
    crc = crc16(payload, (uint16_t)length, crc);
    uint8_t footer[PROTO_CRC_SIZE] = { (uint8_t)(crc >> 8), (uint8_t)crc };

    if (nx_packet_allocate(&NxAppPool, &packet, NX_TCP_PACKET, SEND_TIMEOUT) != NX_SUCCESS) {
        printf("[-] TCP: plus de paquet libre\r\n");
        return false;
    }

    UINT status = nx_packet_data_append(packet, header, sizeof(header), &NxAppPool, SEND_TIMEOUT);
    if (status == NX_SUCCESS && length > 0) {
        status = nx_packet_data_append(packet, (VOID *)payload, length, &NxAppPool, SEND_TIMEOUT);
    }
    if (status == NX_SUCCESS) {
        status = nx_packet_data_append(packet, footer, sizeof(footer), &NxAppPool, SEND_TIMEOUT);
    }
    if (status == NX_SUCCESS) {
        status = nx_tcp_socket_send(&tcp_socket, packet, SEND_TIMEOUT);
    }
    if (status != NX_SUCCESS) {
        printf("[-] TCP: erreur envoi 0x%02X\r\n", status);
        nx_packet_release(packet);
        return false;
    }
    return true;
}

/* ==================== INTERFACE PUBLIQUE ==================== */
void TCP_SendTelemetry(const char *json) {
    if (send_message(MSG_TELEMETRY, json, strlen(json))) {
        printf("[TCP] Donnees envoyees au serveur : %s\r\n", json);
    }
}
void TCP_SendStatus(const char *json)    { send_message(MSG_STATUS, json, strlen(json)); }
void TCP_SendError(const char *json)     { send_message(MSG_ERROR, json, strlen(json)); }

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

/* ==================== RECEPTION ==================== */
static void process_command(uint8_t type, uint8_t *payload, uint16_t length) {
    void (*callback)(uint8_t *, uint16_t) = NULL;

    switch (type) {
        case MSG_CMD_KEEPALIVE:
            return;
        case MSG_CMD_INFER:
            callback = cb_infer;
            break;
        case MSG_CMD_CONFIG:
            callback = cb_config;
            break;
        case MSG_CMD_CALIBRATE:
            callback = cb_calibrate;
            break;
        case MSG_CMD_REBOOT:
            printf("[TCP] Redemarrage demande\r\n");
            send_message(MSG_ACK, &type, 1);
            tx_thread_sleep(NX_IP_PERIODIC_RATE / 2);  /* laisse partir l'ACK */
            NVIC_SystemReset();
            return;
        default:
            break;
    }

    printf("[TCP] Commande 0x%02X (%u octets)\r\n", type, length);
    if (callback != NULL) {
        callback(payload, length);
        send_message(MSG_ACK, &type, 1);
    } else {
        TCP_SendError("{\"error\":\"commande non geree\"}");
    }
}

/* Reconstitue les trames octet par octet : TCP peut les couper ou les regrouper */
static void receive_byte(uint8_t byte) {
    if (rx_len == 0 && byte != PROTO_MAGIC_0) {
        return;
    }
    if (rx_len == 1 && byte != PROTO_MAGIC_1) {
        rx_len = (byte == PROTO_MAGIC_0) ? 1 : 0;
        return;
    }
    rx_frame[rx_len++] = byte;
    if (rx_len < PROTO_HEADER_SIZE) {
        return;
    }

    uint16_t length = ((uint16_t)rx_frame[3] << 8) | rx_frame[4];
    if (length > PROTO_MAX_PAYLOAD) {
        printf("[-] TCP: longueur invalide\r\n");
        rx_len = 0;
        return;
    }
    if (rx_len < PROTO_HEADER_SIZE + length + PROTO_CRC_SIZE) {
        return;
    }
    rx_len = 0;

    const uint8_t *footer = &rx_frame[PROTO_HEADER_SIZE + length];
    if (crc16(rx_frame, PROTO_HEADER_SIZE + length, 0xFFFF) != (((uint16_t)footer[0] << 8) | footer[1])) {
        printf("[-] TCP: CRC invalide\r\n");
        return;
    }
    process_command(rx_frame[2], &rx_frame[PROTO_HEADER_SIZE], length);
}

/* Retourne quand la connexion est perdue */
static void handle_connection(void) {
    NX_PACKET *packet;
    char status_json[64];
    uint32_t last_keepalive = HAL_GetTick();

    rx_len = 0;
    snprintf(status_json, sizeof(status_json), "{\"boot\":\"ok\",\"uptime\":%lu}", HAL_GetTick() / 1000);
    TCP_SendStatus(status_json);

    while (1) {
        UINT status = nx_tcp_socket_receive(&tcp_socket, &packet, NX_IP_PERIODIC_RATE);
        if (status == NX_SUCCESS) {
            for (NX_PACKET *part = packet; part != NULL; part = part->nx_packet_next) {
                for (UCHAR *p = part->nx_packet_prepend_ptr; p < part->nx_packet_append_ptr; p++) {
                    receive_byte(*p);
                }
            }
            nx_packet_release(packet);
        } else if (status != NX_NO_PACKET) {
            return;
        }

        if (HAL_GetTick() - last_keepalive >= KEEPALIVE_MS) {
            last_keepalive = HAL_GetTick();
            send_message(MSG_CMD_KEEPALIVE, NULL, 0);
        }
    }
}

/* ==================== THREAD ==================== */
static VOID tcp_thread_entry(ULONG thread_input) {
    (void)thread_input;

    while (!Network_IsConnected()) {
        tx_thread_sleep(NX_IP_PERIODIC_RATE);
    }

    UINT status = nx_tcp_socket_create(&NetXDuoEthIpInstance, &tcp_socket, "Reverse TCP",
                                       NX_IP_NORMAL, NX_FRAGMENT_OKAY, NX_IP_TIME_TO_LIVE,
                                       TCP_WINDOW, NX_NULL, NX_NULL);
    if (status != NX_SUCCESS) {
        printf("[-] TCP: erreur socket 0x%02X\r\n", status);
        return;
    }

    while (1) {
        status = nx_tcp_client_socket_bind(&tcp_socket, NX_ANY_PORT, NX_IP_PERIODIC_RATE);
        if (status == NX_SUCCESS) {
            printf("[TCP] Connexion au serveur...\r\n");
            status = nx_tcp_client_socket_connect(&tcp_socket, SERVER_IP, SERVER_PORT, CONNECT_TIMEOUT);
        }
        if (status == NX_SUCCESS) {
            printf("[+] TCP: connecte\r\n");
            connected = true;
            handle_connection();
            connected = false;
            printf("[-] TCP: connexion perdue\r\n");
        } else {
            printf("[-] TCP: echec connexion 0x%02X\r\n", status);
        }

        nx_tcp_socket_disconnect(&tcp_socket, NX_IP_PERIODIC_RATE);
        nx_tcp_client_socket_unbind(&tcp_socket);
        tx_thread_sleep(RECONNECT_DELAY);
    }
}

void TCP_Init(void) {
    if (tx_thread_create(&tcp_thread, "TCP Thread", tcp_thread_entry, 0,
                         tcp_thread_stack, sizeof(tcp_thread_stack),
                         11, 11, TX_NO_TIME_SLICE, TX_AUTO_START) != TX_SUCCESS) {
        printf("[-] TCP: erreur creation thread\r\n");
    }
}
