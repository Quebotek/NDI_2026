#include "LcdI2C.h"
#include <stdio.h>
#include <string.h>

extern I2C_HandleTypeDef hi2c1; /* même bus que les capteurs : à utiliser depuis leur thread */

static int present = 0;

#define LCD_BACKLIGHT   0x08
#define LCD_ENABLE      0x04
#define LCD_RS          0x01
#define LCD_RW          0x02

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

/* Relit un caractère dans la mémoire de l'écran */
static uint8_t LCD_ReadChar(void)
{
    uint8_t base = 0xF0 | LCD_RW | LCD_RS | LCD_BACKLIGHT; /* D4-D7 à 1 = entrées du PCF8574 */
    uint8_t val = 0;

    for (int i = 0; i < 2; i++)
    {
        uint8_t seq[2] = { base, (uint8_t)(base | LCD_ENABLE) };
        uint8_t lu = 0;
        HAL_I2C_Master_Transmit(&hi2c1, LCD_I2C_ADDR, seq, 2, 50);
        HAL_I2C_Master_Receive(&hi2c1, LCD_I2C_ADDR, &lu, 1, 50);
        HAL_I2C_Master_Transmit(&hi2c1, LCD_I2C_ADDR, &base, 1, 50);
        val = (uint8_t)((val << 4) | (lu >> 4));
    }
    return val;
}

void LCD_Init(void)
{
    present = (HAL_I2C_IsDeviceReady(&hi2c1, LCD_I2C_ADDR, 3, 10) == HAL_OK);
    if (!present) return; /* la balise marche aussi sans écran */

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

    LCD_Print("N");
    LCD_SetCursor(0, 0);
    uint8_t lu = LCD_ReadChar();
    printf("[%c] Ecran LCD detecte, relecture %s (0x%02X, attendu 0x4E)\r\n",
           lu == 'N' ? '+' : '-', lu == 'N' ? "OK" : "en echec", lu);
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

void LCD_Ligne(uint8_t row, const char *texte)
{
    static char affiche[2][17];
    char ligne[17];

    snprintf(ligne, sizeof(ligne), "%-16s", texte);
    if (!present)
    {
        LCD_Init(); /* écran branché après le démarrage */
        if (!present) return;
        memset(affiche, 0, sizeof(affiche));
    }
    if (strcmp(ligne, affiche[row]) == 0) return;
    strcpy(affiche[row], ligne);
    LCD_SetCursor(0, row);
    LCD_Print(ligne);
}
