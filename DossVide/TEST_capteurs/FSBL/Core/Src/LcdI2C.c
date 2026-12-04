#include "LcdI2C.h"
#include <stdio.h>

extern I2C_HandleTypeDef hi2c1; /* Remplacez par hi2c1 si l'écran est resté sur I2C1 */

#define LCD_BACKLIGHT   0x08
#define LCD_ENABLE      0x04
#define LCD_RS          0x01

static void LCD_WriteNibble(uint8_t nibble, uint8_t rs)
{
    uint8_t base = (nibble & 0xF0) | rs | LCD_BACKLIGHT;
    uint8_t seq[3] = {
        base,                           /* 1. Données stables, EN = 0 */
        (uint8_t)(base | LCD_ENABLE),   /* 2. Front montant, EN = 1   */
        base                            /* 3. Front descendant, EN = 0 (validation) */
    };

    HAL_I2C_Master_Transmit(&hi2c1, LCD_I2C_ADDR, seq, 3, 50);
    HAL_Delay(1); /* Temps d'exécution HD44780 (> 37 µs) */
}

static void LCD_SendByte(uint8_t byte, uint8_t rs)
{
    LCD_WriteNibble(byte & 0xF0, rs);
    LCD_WriteNibble((byte << 4) & 0xF0, rs);
}

static void LCD_SendCmd(uint8_t cmd)
{
    LCD_SendByte(cmd, 0x00);
    if (cmd == 0x01 || cmd == 0x02)
    {
        HAL_Delay(3);
    }
}

void LCD_Init(void)
{
    HAL_Delay(100); /* Attente stabilisation alimentation écran */

    /* Séquence officielle de resynchronisation 4 bits HD44780 */
    LCD_WriteNibble(0x30, 0x00);
    HAL_Delay(5);
    LCD_WriteNibble(0x30, 0x00);
    HAL_Delay(2);
    LCD_WriteNibble(0x30, 0x00);
    HAL_Delay(2);
    LCD_WriteNibble(0x20, 0x00); /* Passage effectif en mode 4 bits */
    HAL_Delay(2);

    LCD_SendCmd(0x28); /* 2 lignes, police 5x8 */
    LCD_SendCmd(0x08); /* Extinction temporaire affichage */
    LCD_SendCmd(0x01); /* Effacement complet de la RAM */
    LCD_SendCmd(0x06); /* Incrémentation curseur vers la droite */
    LCD_SendCmd(0x0C); /* Allumage affichage, curseur masqué */
}

void LCD_Clear(void)
{
    LCD_SendCmd(0x01);
}

void LCD_SetCursor(uint8_t col, uint8_t row)
{
    uint8_t addr = (row == 0) ? (0x80 + col) : (0xC0 + col);
    LCD_SendCmd(addr);
}

void LCD_Print(const char *str)
{
    while (*str)
    {
        LCD_SendByte((uint8_t)(*str++), LCD_RS);
    }
}

void LCD_PrintSensors(float temp, float hum, float press_hpa, uint8_t press_ok)
{
    char line1[17];
    char line2[17];

    int t_ent = (int)temp;
    int t_dec = (int)((temp - t_ent) * 10.0f);
    if (t_dec < 0) t_dec = -t_dec;

    int h_ent = (int)hum;
    int h_dec = (int)((hum - h_ent) * 10.0f);

    snprintf(line1, sizeof(line1), "T:%d.%dC H:%d.%d%%   ", t_ent, t_dec, h_ent, h_dec);
    LCD_SetCursor(0, 0);
    LCD_Print(line1);

    if (press_ok)
    {
        int p_ent = (int)press_hpa;
        int p_dec = (int)((press_hpa - p_ent) * 10.0f);
        snprintf(line2, sizeof(line2), "P: %d.%d hPa    ", p_ent, p_dec);
    }
    else
    {
        snprintf(line2, sizeof(line2), "P: Capteur N/A  ");
    }
    LCD_SetCursor(0, 1);
    LCD_Print(line2);
}
