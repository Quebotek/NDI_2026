/* Barre de 5 LED selon la température (code de la branche « capteurs »).
 * Inclus seulement par sensors.c. */
#ifndef ALLUMELED_H
#define ALLUMELED_H

#include "main.h"

/* Tableau constant de pointeurs vers les ports GPIO des 5 LEDs */
static GPIO_TypeDef * const ledPort[5] = { GPIOD, GPIOD, GPIOA, GPIOG, GPIOG };
static const uint16_t ledPin[5]        = { GPIO_PIN_12, GPIO_PIN_7, GPIO_PIN_3, GPIO_PIN_2, GPIO_PIN_1 };

/* Seuils de température en °C pour le bargraphe à 5 LEDs */
static const float seuil[5]            = { 0.0f, 20.0f, 23.0f, 26.0f, 27.0f };

static void AllumeLed_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* Activation des horloges des ports utilisés (GPIOD, GPIOA, GPIOG) */
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    for (int i = 0; i < 5; i++)
    {
        /* État initial éteint avant configuration de la broche */
        HAL_GPIO_WritePin(ledPort[i], ledPin[i], GPIO_PIN_RESET);

        GPIO_InitStruct.Pin = ledPin[i];
        HAL_GPIO_Init(ledPort[i], &GPIO_InitStruct);
    }
}

static void afficherNiveau(float temperature)
{
    for (int i = 0; i < 5; i++)
    {
        HAL_GPIO_WritePin(ledPort[i], ledPin[i],
                          (temperature >= seuil[i]) ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

#endif
