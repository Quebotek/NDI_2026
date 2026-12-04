/**
 * @file meteo.c
 * @brief Prévision météo à 3 h par le modèle d'IA embarqué (X-CUBE-AI, sur le CPU)
 *
 * Le modèle attend la variation de pression sur 3 h d'une station fixe. Comme la pression
 * change aussi quand l'explorateur monte ou descend, seules les variations mesurées sans
 * faire de pas sont comptées. Pendant les 3 premières heures, la variation part du démarrage.
 */

#include "meteo.h"
/* chemin complet : le projet a un autre network.h (Ethernet) */
#include "../../X-CUBE-AI/App/network.h"
#include "../../X-CUBE-AI/App/network_data.h"
#include "../../X-CUBE-AI/App/model_data.h"
#include "main.h"
#include <math.h>
#include <stdio.h>

#define HISTORIQUE_MIN   180       /* 3 h, une valeur par minute */
#define SAUT_MAX_HPA     (0.3f)    /* par minute : au-delà, c'est un déplacement (ascenseur, voiture) */

AI_ALIGNED(32) static ai_u8 activations[AI_NETWORK_DATA_ACTIVATIONS_SIZE];
static float entrees[MODEL_N_ENTREES], probas[MODEL_N_CLASSES];
static ai_handle reseau = AI_HANDLE_NULL;
static ai_buffer *entree, *sortie;
static int pret = 0;

static float historique[HISTORIQUE_MIN];
static int   position = 0;
static float tendance = 0.0f, delta3h = 0.0f;   /* hPa */
static float pressionPrec = 0.0f;
static uint32_t pasPrec = 0, minutePrec = 0;

static int inferer(const float mesures[MODEL_N_MESURES]) {
  model_preparer_entrees(mesures, entrees);
  entree[0].data = AI_HANDLE_PTR(entrees);
  sortie[0].data = AI_HANDLE_PTR(probas);
  return ai_network_run(reseau, entree, sortie) == 1;
}

/* Compare les résultats de la carte à ceux obtenus à l'entraînement */
static int autotest(void) {
  for (int t = 0; t < MODEL_N_TESTS; t++) {
    if (!inferer(MODEL_TEST_BRUT[t])) return 0;
    for (int k = 0; k < MODEL_N_CLASSES; k++)
      if (!(fabsf(probas[k] - MODEL_TEST_ATTENDU[t][k]) <= MODEL_TEST_TOLERANCE)) return 0;
  }
  return 1;
}

void meteo_init(void) {
  const ai_handle tables[] = { AI_HANDLE_PTR(activations) };
  ai_error err = ai_network_create_and_init(&reseau, tables, NULL);
  if (err.type != AI_ERROR_NONE) {
    printf("[-] IA meteo: creation impossible (type %d, code %d)\r\n", (int)err.type, (int)err.code);
    return;
  }
  entree = ai_network_inputs_get(reseau, NULL);
  sortie = ai_network_outputs_get(reseau, NULL);
  pret = autotest();
  printf(pret ? "[+] IA meteo: autotest OK\r\n" : "[-] IA meteo: autotest en echec, pas de prevision\r\n");
}

static void suivre_pression(const BaliseData *d) {
  uint32_t now = HAL_GetTick();
  if (pressionPrec > 0.0f && now - minutePrec < 60000u) return;
  float saut = d->pressure - pressionPrec;
  if (pressionPrec > 0.0f && d->steps == pasPrec && fabsf(saut) < SAUT_MAX_HPA) tendance += saut;
  minutePrec = now;
  pressionPrec = d->pressure;
  pasPrec = d->steps;
  delta3h = tendance - historique[position];    /* valeur d'il y a 3 h, 0 au début */
  historique[position] = tendance;
  position = (position + 1) % HISTORIQUE_MIN;
}

int meteo_prevoir(const BaliseData *d, Prevision *p) {
  if (!pret || d->pressure < 200.0f) return 0;
  suivre_pression(d);
  if (d->humidity < 0.0f) return 0;

  float mesures[MODEL_N_MESURES];
  mesures[MES_TEMP_C] = d->temperature;
  mesures[MES_HUMIDITE_PCT] = d->humidity;
  mesures[MES_PRESSION_HPA] = d->pressure;
  mesures[MES_DELTA_PRESSION] = delta3h;
  mesures[MES_ALTITUDE_M] = d->altitude;
  if (!inferer(mesures)) return 0;

  p->niveau = model_niveau(probas);
  p->type = p->niveau ? model_type(probas, d->temperature) : CLASSE_TEMPS_STABLE;
  p->risque = (int)lroundf(100.0f * (1.0f - probas[CLASSE_TEMPS_STABLE]));
  return 1;
}
