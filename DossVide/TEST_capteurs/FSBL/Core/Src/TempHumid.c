/* Includes ------------------------------------------------------------------*/
#include "TempHumid.h"

/* Instance I2C2 déclarée dans main.c */
extern I2C_HandleTypeDef hi2c1;

/* Calcul du CRC-8 Sensirion (Polynôme 0x31, Init 0xFF) */
static uint8_t SHT40_CheckCRC(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0xFF;
    for (uint8_t i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0; bit < 8; bit++)
        {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0x31;
            else
                crc = (crc << 1);
        }
    }
    return crc;
}

/* Vérification de présence du SHT40 via lecture du numéro de série 32 bits */
HAL_StatusTypeDef SHT40_Init(uint32_t *serial_number)
{
    uint8_t cmd = SHT40_CMD_READ_SERIAL;
    uint8_t rx_buf[6];

    if (HAL_I2C_Master_Transmit(&hi2c1, SHT40_I2C_ADDR, &cmd, 1, 100) != HAL_OK)
        return HAL_ERROR;

    HAL_Delay(1);

    if (HAL_I2C_Master_Receive(&hi2c1, SHT40_I2C_ADDR, rx_buf, 6, 100) != HAL_OK)
        return HAL_ERROR;

    if (SHT40_CheckCRC(&rx_buf[0], 2) != rx_buf[2] ||
        SHT40_CheckCRC(&rx_buf[3], 2) != rx_buf[5])
        return HAL_ERROR;

    if (serial_number != NULL)
    {
        *serial_number = ((uint32_t)rx_buf[0] << 24) |
                         ((uint32_t)rx_buf[1] << 16) |
                         ((uint32_t)rx_buf[3] << 8)  |
                         ((uint32_t)rx_buf[4]);
    }

    return HAL_OK;
}

/* Lecture simultanée de la température (°C) et de l'humidité relative (%) */
HAL_StatusTypeDef SHT40_ReadTempHumidity(float *temperature, float *humidity)
{
    uint8_t cmd = SHT40_CMD_MEASURE_HIGH;
    uint8_t rx_buf[6];

    /* 1. Envoi de la commande de mesure */
    if (HAL_I2C_Master_Transmit(&hi2c1, SHT40_I2C_ADDR, &cmd, 1, 100) != HAL_OK)
        return HAL_ERROR;

    /* 2. Attente de la fin de conversion (8.3 ms max -> 10 ms de marge) */
    HAL_Delay(10);

    /* 3. Lecture des 6 octets (T_MSB, T_LSB, T_CRC, RH_MSB, RH_LSB, RH_CRC) */
    if (HAL_I2C_Master_Receive(&hi2c1, SHT40_I2C_ADDR, rx_buf, 6, 100) != HAL_OK)
        return HAL_ERROR;

    /* 4. Vérification de l'intégrité des données via CRC-8 */
    if (SHT40_CheckCRC(&rx_buf[0], 2) != rx_buf[2] ||
        SHT40_CheckCRC(&rx_buf[3], 2) != rx_buf[5])
        return HAL_ERROR;

    /* 5. Conversion selon les équations de la datasheet */
    uint16_t t_ticks  = ((uint16_t)rx_buf[0] << 8) | rx_buf[1];
    uint16_t rh_ticks = ((uint16_t)rx_buf[3] << 8) | rx_buf[4];

    *temperature = -45.0f + 175.0f * ((float)t_ticks / 65535.0f);
    *humidity    = -6.0f  + 125.0f * ((float)rh_ticks / 65535.0f);

    /* Bornage physique de l'humidité relative [0% ; 100%] */
    if (*humidity > 100.0f) *humidity = 100.0f;
    if (*humidity < 0.0f)   *humidity = 0.0f;

    return HAL_OK;
}
