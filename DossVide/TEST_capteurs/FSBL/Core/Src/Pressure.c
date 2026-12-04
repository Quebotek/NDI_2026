#include "Pressure.h"

extern I2C_HandleTypeDef hi2c1;

HAL_StatusTypeDef LPS22DF_Init(void)
{
    uint8_t who_am_i = 0;
    uint8_t reg_val  = 0;

    /* 1. Vérification de l'identité du capteur (WHO_AM_I = 0xB4) */
    if (HAL_I2C_Mem_Read(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_WHO_AM_I,
                         I2C_MEMADD_SIZE_8BIT, &who_am_i, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if (who_am_i != LPS22DF_WHO_AM_I_VAL)
    {
        return HAL_ERROR;
    }

    /* 2. Reset logiciel (SWRESET = bit 2 de CTRL_REG2) */
    reg_val = 0x04;
    if (HAL_I2C_Mem_Write(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_CTRL_REG2,
                          I2C_MEMADD_SIZE_8BIT, &reg_val, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }
    HAL_Delay(10);

    /* 3. CTRL_REG3 : IF_ADD_INC = 1 (auto-incrémentation d'adresse en lecture rafale) */
    reg_val = 0x01;
    if (HAL_I2C_Mem_Write(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_CTRL_REG3,
                          I2C_MEMADD_SIZE_8BIT, &reg_val, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 4. CTRL_REG2 : BDU = 1 (bit 3) + EN_LPFP = 1 (bit 4) pour filtrage passe-bas */
    reg_val = 0x18;
    if (HAL_I2C_Mem_Write(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_CTRL_REG2,
                          I2C_MEMADD_SIZE_8BIT, &reg_val, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 5. CTRL_REG1 : ODR = 10 Hz (0011 << 3 = 0x18) | AVG = 16 (010 = 0x02) -> 0x1A */
    reg_val = 0x1A;
    if (HAL_I2C_Mem_Write(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_CTRL_REG1,
                          I2C_MEMADD_SIZE_8BIT, &reg_val, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    return HAL_OK;
}

HAL_StatusTypeDef LPS22DF_ReadData(float *pressure_hpa, float *temperature_c)
{
    uint8_t status = 0;
    uint8_t raw[5] = {0};

    /* 1. Vérifier si de nouvelles données sont prêtes (P_DA = bit 0, T_DA = bit 1) */
    if (HAL_I2C_Mem_Read(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_STATUS,
                         I2C_MEMADD_SIZE_8BIT, &status, 1, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    if ((status & 0x03) == 0)
    {
        return HAL_BUSY; /* Conversion en cours, pas encore de nouvelle mesure */
    }

    /* 2. Lecture en rafale des 5 octets : PRESS_OUT_XL (0x28) -> TEMP_OUT_H (0x2C) */
    if (HAL_I2C_Mem_Read(&hi2c1, LPS22DF_I2C_ADDR, LPS22DF_REG_PRESS_XL,
                         I2C_MEMADD_SIZE_8BIT, raw, 5, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /* 3. Reconstruction pression 24 bits signée (complément à 2) */
    int32_t raw_press = (int32_t)(((uint32_t)raw[2] << 16) |
                                  ((uint32_t)raw[1] << 8)  |
                                   (uint32_t)raw[0]);
    if (raw_press & 0x00800000)
    {
        raw_press |= 0xFF000000; /* Extension de signe 24 -> 32 bits */
    }

    /* 4. Reconstruction température 16 bits signée */
    int16_t raw_temp = (int16_t)(((uint16_t)raw[4] << 8) | (uint16_t)raw[3]);

    /* 5. Conversion physique */
    if (pressure_hpa != NULL)
    {
        *pressure_hpa = (float)raw_press / LPS22DF_PRESS_SENS;
    }

    if (temperature_c != NULL)
    {
        *temperature_c = (float)raw_temp / LPS22DF_TEMP_SENS;
    }

    return HAL_OK;
}
