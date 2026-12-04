/**
 * @file tcp_protocol.h
 * @brief Protocole Reverse TCP pour STM32N6 + NPU
 * 
 * Format message:
 * [MAGIC:2][TYPE:1][LENGTH:2][PAYLOAD:N][CRC16:2]
 */

#ifndef __TCP_PROTOCOL_H__
#define __TCP_PROTOCOL_H__

#include <stdint.h>
#include <stdbool.h>

/* Magic bytes */
#define PROTO_MAGIC_0       0xBE
#define PROTO_MAGIC_1       0xEF
#define PROTO_HEADER_SIZE   5
#define PROTO_CRC_SIZE      2
#define PROTO_MAX_PAYLOAD   512

/* Types de messages */
typedef enum {
    /* Serveur → STM32 */
    MSG_CMD_KEEPALIVE   = 0x00,
    MSG_CMD_INFER       = 0x01,
    MSG_CMD_CONFIG      = 0x02,
    MSG_CMD_CALIBRATE   = 0x03,
    MSG_CMD_REBOOT      = 0x04,
    
    /* STM32 → Serveur */
    MSG_TELEMETRY       = 0x10,
    MSG_STATUS          = 0x11,
    MSG_ACK             = 0x1F,
    MSG_ERROR           = 0x1E
} MessageType_t;

/* Structure message */
typedef struct {
    uint8_t type;
    uint16_t length;
    uint8_t payload[PROTO_MAX_PAYLOAD];
} Message_t;

/* Callbacks */
typedef void (*CmdInferCallback_t)(uint8_t* payload, uint16_t len);
typedef void (*CmdConfigCallback_t)(uint8_t* payload, uint16_t len);
typedef void (*CmdCalibrateCallback_t)(uint8_t* payload, uint16_t len);

/* Interface publique */
void TCP_Init(void);
void TCP_SendTelemetry(const char* json);
void TCP_SendStatus(const char* json);
void TCP_SendError(const char* json);
void TCP_RegisterCallbacks(CmdInferCallback_t infer_cb, 
                           CmdConfigCallback_t config_cb,
                           CmdCalibrateCallback_t calib_cb);

/* État de connexion */
bool TCP_IsConnected(void);

#endif /* __TCP_PROTOCOL_H__ */
