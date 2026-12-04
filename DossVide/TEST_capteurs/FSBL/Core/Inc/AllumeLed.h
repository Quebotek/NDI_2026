#ifndef __ALLUMELED_H
#define __ALLUMELED_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* Initialisation des 5 broches LED en sortie Push-Pull */
void AllumeLed_Init(void);

/* Allume progressivement les 5 LEDs selon la température mesurée */
void afficherNiveau(float temperature);

#ifdef __cplusplus
}
#endif

#endif /* __ALLUMELED_H */
