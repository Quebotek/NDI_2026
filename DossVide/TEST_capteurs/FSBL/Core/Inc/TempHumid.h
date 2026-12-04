#ifndef __TEMPHUMID_H
#define __TEMPHUMID_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

/* Adresse I2C et commandes du capteur Sensirion SHT40-AD1B */
#define SHT40_I2C_ADDR          (0x44 << 1)
#define SHT40_CMD_MEASURE_HIGH  0xFD
#define SHT40_CMD_MEASURE_MED   0xF6
#define SHT40_CMD_MEASURE_LOW   0xE0
#define SHT40_CMD_READ_SERIAL   0x89
#define SHT40_CMD_SOFT_RESET    0x94

/* Prototypes des fonctions accessibles depuis main.c */
HAL_StatusTypeDef SHT40_Init(uint32_t *serial_number);
HAL_StatusTypeDef SHT40_ReadTempHumidity(float *temperature, float *humidity);

#ifdef __cplusplus
}
#endif

#endif /* __TEMPHUMID_H */
