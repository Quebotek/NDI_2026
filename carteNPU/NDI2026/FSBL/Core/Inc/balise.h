/*
 * balise.h — Balise de l'explorateur (navigation à l'estime), version STM32CubeIDE / HAL
 * Nuit de l'Info 2026 — sujet 2018 « L'assistance numérique d'un explorateur en conditions extrêmes »
 *
 * Dans main.c (sections USER CODE) :
 *   USER CODE BEGIN Includes  ->  #include "balise.h"
 *   USER CODE BEGIN WHILE     ->  balise_init();   (juste avant while(1), après l'init du port série)
 *   USER CODE BEGIN 3         ->  balise_loop();
 *
 * Périphériques attendus (générés par CubeMX) : hi2c1 sur Arduino D14/D15 et l'UART du ST-LINK à 115200
 *   (Nucleo-64 : PB9/PB8 + huart2 ; NUCLEO-N657X0-Q : PC1/PH9 + huart1, choisi automatiquement).
 */
#ifndef BALISE_H
#define BALISE_H

#include <stdint.h>

/* Dernières valeurs calculées par la balise */
typedef struct {
  double   lat, lon;        /* position, degrés */
  float    x, y;            /* m depuis le camp (x = est, y = nord) */
  float    heading;         /* cap, degrés, sens horaire depuis le nord */
  float    altitude;        /* m */
  float    temperature;     /* °C (SHT40, sinon LPS22DF) */
  float    humidity;        /* % (SHT40), -1 si indisponible */
  float    pressure;        /* hPa (LPS22DF) */
  uint32_t steps;           /* pas depuis le camp */
  int32_t  mag[3];          /* champ magnétique, mG */
  int32_t  gyro[3];         /* vitesse angulaire sans biais, mdps */
  int      moving;          /* 1 si la carte bouge */
  int      compass;         /* 1 si la boussole recale le cap */
} BaliseData;

void balise_init(void);                /* capteurs + calibration (~15 s) */
void balise_loop(void);                /* à appeler souvent (au moins toutes les 20 ms) */
void balise_get_data(BaliseData *d);
void balise_command(char c);           /* 'r' = retour au camp, 'c' = recalibration (depuis un autre thread) */
void balise_set_serial(int on);        /* 0 : ni JSON de position ni lecture de commandes sur le port série */
void balise_delay_ms(uint32_t ms);     /* HAL_Delay par défaut ; à redéfinir sous RTOS (tx_thread_sleep) */

#endif
