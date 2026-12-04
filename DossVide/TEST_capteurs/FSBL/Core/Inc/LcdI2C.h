#ifndef __LCD_I2C_H
#define __LCD_I2C_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

/* Adresse 7-bit du module PCF8574 : 0x27 (ou 0x3F selon la variante) */
#define LCD_I2C_ADDR    (0x27 << 1)

void LCD_Init(void);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t col, uint8_t row);
void LCD_Print(const char *str);
void LCD_PrintSensors(float temp, float hum, float press_hpa, uint8_t press_ok);

#ifdef __cplusplus
}
#endif

#endif /* __LCD_I2C_H */
