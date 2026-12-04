/**
 * @file meteo.h
 * @brief Prévision météo à 3 h par le modèle d'IA embarqué (X-CUBE-AI, sur le CPU)
 */

#ifndef METEO_H
#define METEO_H

#include "balise.h"

typedef struct {
  int type;      /* CLASSE_* de model_data.h : 0 stable, 1 brouillard, 2 pluie, 3 neige/verglas, 4 orage */
  int niveau;    /* 0 faible, 1 modéré, 2 élevé */
  int risque;    /* % de risque de mauvais temps */
} Prevision;

void meteo_init(void);                                  /* crée le réseau et vérifie ses résultats */
int  meteo_prevoir(const BaliseData *d, Prevision *p);  /* à appeler chaque seconde ; 0 si pas de prévision */

#endif
