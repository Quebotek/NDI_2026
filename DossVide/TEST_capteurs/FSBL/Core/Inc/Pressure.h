#ifndef __PRESSURE_H
#define __PRESSURE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

/* Adresse I2C 7-bit du LPS22DF sur X-NUCLEO-IKS4A1 (SA0 = 0 -> 0x5C) */
#define LPS22DF_I2C_ADDR        (0x5D << 1)
#define LPS22DF_WHO_AM_I_VAL    0xB4

/* Registres du LPS22DF (AN5699 - Table 2) */
#define LPS22DF_REG_WHO_AM_I    0x0F
#define LPS22DF_REG_CTRL_REG1   0x10
#define LPS22DF_REG_CTRL_REG2   0x11
#define LPS22DF_REG_CTRL_REG3   0x12
#define LPS22DF_REG_STATUS      0x27
#define LPS22DF_REG_PRESS_XL    0x28

/* Sensibilités officielles */
#define LPS22DF_PRESS_SENS      4096.0f   /* LSB / hPa */
#define LPS22DF_TEMP_SENS       100.0f    /* LSB / °C  */

/* Prototypes */
HAL_StatusTypeDef LPS22DF_Init(void);
HAL_StatusTypeDef LPS22DF_ReadData(float *pressure_hpa, float *temperature_c);

#ifdef __cplusplus
}
#endif

#endif /* __PRESSURE_H */
