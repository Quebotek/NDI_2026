/**
  ******************************************************************************
  * @file    app_x-cube-ai.c
  * @brief   NDI — prévision météo à 3 h : modèle X-CUBE-AI sur le CPU + test par port série.
  *
  * Port série : LPUART1 (PE5/PE6), relié au port COM virtuel du ST-LINK, 115200 bauds 8N1.
  *
  * Au démarrage : autotest, temps d'inférence, prévision sur les 6 scénarios de test.
  * Ensuite : saisir une ligne de 5 valeurs séparées par des espaces ou des ';' puis Entrée :
  *     temp_c  humidite_pct  pression_hpa  delta_pression_3h  altitude_m
  *     exemple : 4 97 880 -2 1100
  ******************************************************************************
  */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "main.h"
#include "app_x-cube-ai.h"
#include "network.h"
#include "network_data.h"
#include "model_data.h"

extern UART_HandleTypeDef hlpuart1;

AI_ALIGNED(32) static ai_u8 activations[AI_NETWORK_DATA_ACTIVATIONS_SIZE];
AI_ALIGNED(32) static float tampon_entrees[MODEL_N_ENTREES];
AI_ALIGNED(32) static float tampon_probas[MODEL_N_CLASSES];

static ai_handle reseau = AI_HANDLE_NULL;
static ai_buffer *ai_entree = NULL;
static ai_buffer *ai_sortie = NULL;
static float *entrees = NULL;
static float *probas = NULL;

volatile int   ia_etat = 0;      /* 1 OK, -1 création, -2 tampons, -3 autotest */
volatile int   ia_erreurs = -1;
volatile float ia_duree_us = 0.0f;

/* ---------- Port série ---------- */

static void serie_ecrire(const char *texte)
{
  HAL_UART_Transmit(&hlpuart1, (const uint8_t *)texte, (uint16_t)strlen(texte), HAL_MAX_DELAY);
}

/* Écrit un nombre à virgule sans printf flottant (non activé par défaut avec newlib-nano) */
static void texte_decimal(char *dest, size_t taille, float valeur, int decimales)
{
  long facteur = 1;
  for (int i = 0; i < decimales; i++)
    facteur *= 10;
  long n = lroundf(valeur * (float)facteur);
  const char *signe = (n < 0) ? "-" : "";
  if (n < 0)
    n = -n;
  if (decimales == 0)
    snprintf(dest, taille, "%s%ld", signe, n);
  else
    snprintf(dest, taille, "%s%ld.%0*ld", signe, n / facteur, decimales, n % facteur);
}

static int serie_lire_ligne(char *ligne, int taille)
{
  int n = 0;
  uint8_t c;

  while (1)
  {
    if (HAL_UART_Receive(&hlpuart1, &c, 1, HAL_MAX_DELAY) != HAL_OK)
      continue;
    if (c == '\r' || c == '\n')
    {
      if (n == 0)
        continue;
      serie_ecrire("\r\n");
      ligne[n] = '\0';
      return n;
    }
    if ((c == 0x08 || c == 0x7F) && n > 0)
    {
      n--;
      serie_ecrire("\b \b");
      continue;
    }
    if (c >= 0x20 && c < 0x7F && n < taille - 1)
    {
      ligne[n++] = (char)c;
      HAL_UART_Transmit(&hlpuart1, &c, 1, HAL_MAX_DELAY);
    }
  }
}

static int lire_mesures(const char *ligne, float mesures[MODEL_N_MESURES])
{
  const char *p = ligne;

  for (int i = 0; i < MODEL_N_MESURES; i++)
  {
    while (*p == ' ' || *p == ';' || *p == '\t')
      p++;
    char *fin;
    mesures[i] = strtof(p, &fin);
    if (fin == p)
      return 0;
    p = fin;
  }
  return 1;
}

/* ---------- Modèle ---------- */

static int ia_inferer(const float mesures[MODEL_N_MESURES])
{
  model_preparer_entrees(mesures, entrees);
  return (ai_network_run(reseau, ai_entree, ai_sortie) == 1) ? 0 : -1;
}

static int ia_autotest(void)
{
  int erreurs = 0;

  for (int t = 0; t < MODEL_N_TESTS; t++)
  {
    if (ia_inferer(MODEL_TEST_BRUT[t]) != 0)
    {
      erreurs += 100;
      continue;
    }
    for (int i = 0; i < MODEL_N_ENTREES; i++)
      if (fabsf(entrees[i] - MODEL_TEST_NORM[t][i]) > MODEL_TEST_TOLERANCE_NORM) erreurs++;
    for (int k = 0; k < MODEL_N_CLASSES; k++)
      if (fabsf(probas[k] - MODEL_TEST_ATTENDU[t][k]) > MODEL_TEST_TOLERANCE) erreurs++;
    if (model_niveau(probas) != MODEL_TEST_NIVEAU[t]) erreurs++;
    if (model_type(probas, MODEL_TEST_BRUT[t][MES_TEMP_C]) != MODEL_TEST_TYPE[t]) erreurs++;
  }
  return erreurs;
}

static void afficher_prevision(const char *titre, const float mesures[MODEL_N_MESURES])
{
  char ligne[160], a[16], b[16], c[16], d[16], e[16];

  if (ia_inferer(mesures) != 0)
  {
    serie_ecrire("  Erreur d'inference\r\n");
    return;
  }

  int niveau = model_niveau(probas);
  int type = model_type(probas, mesures[MES_TEMP_C]);

  snprintf(ligne, sizeof ligne, "\r\n== %s ==\r\n", titre);
  serie_ecrire(ligne);

  texte_decimal(a, sizeof a, mesures[MES_TEMP_C], 1);
  texte_decimal(b, sizeof b, mesures[MES_HUMIDITE_PCT], 0);
  texte_decimal(c, sizeof c, mesures[MES_PRESSION_HPA], 1);
  texte_decimal(d, sizeof d, mesures[MES_DELTA_PRESSION], 1);
  texte_decimal(e, sizeof e, mesures[MES_ALTITUDE_M], 0);
  snprintf(ligne, sizeof ligne, "  Mesures : %s C | %s %% | %s hPa | %s hPa/3h | %s m\r\n", a, b, c, d, e);
  serie_ecrire(ligne);

  serie_ecrire("  Probabilites a 3 h :\r\n");
  for (int k = 0; k < MODEL_N_CLASSES; k++)
  {
    texte_decimal(a, sizeof a, 100.0f * probas[k], 1);
    snprintf(ligne, sizeof ligne, "    %-14s %6s %%\r\n", MODEL_NOMS_CLASSES[k], a);
    serie_ecrire(ligne);
  }

  texte_decimal(a, sizeof a, 100.0f * (1.0f - probas[CLASSE_TEMPS_STABLE]), 0);
  snprintf(ligne, sizeof ligne, "  >> Risque 3h : %s (%s %%) - %s\r\n",
           MODEL_NOMS_NIVEAUX[niveau], a, (niveau > 0) ? MODEL_NOMS_CLASSES[type] : "Temps stable");
  serie_ecrire(ligne);
}

void MX_X_CUBE_AI_Init(void)
{
  char ligne[120], a[16];
  const ai_handle tables_activations[] = { AI_HANDLE_PTR(activations) };

  serie_ecrire("\r\n\r\n=== NDI - IA meteo a 3 h (X-CUBE-AI, CPU Cortex-M55) ===\r\n");

  ai_error err = ai_network_create_and_init(&reseau, tables_activations, NULL);
  if (err.type != AI_ERROR_NONE)
  {
    ia_etat = -1;
    snprintf(ligne, sizeof ligne, "Erreur de creation du reseau (type %d, code %d)\r\n", (int)err.type, (int)err.code);
    serie_ecrire(ligne);
    return;
  }

  ai_entree = ai_network_inputs_get(reseau, NULL);
  ai_sortie = ai_network_outputs_get(reseau, NULL);
  if (ai_entree == NULL || ai_sortie == NULL)
  {
    ia_etat = -2;
    serie_ecrire("Erreur : tampons d'entree/sortie introuvables\r\n");
    return;
  }
  if (ai_entree[0].data == NULL)
    ai_entree[0].data = AI_HANDLE_PTR(tampon_entrees);
  if (ai_sortie[0].data == NULL)
    ai_sortie[0].data = AI_HANDLE_PTR(tampon_probas);
  entrees = (float *)ai_entree[0].data;
  probas = (float *)ai_sortie[0].data;

  ia_erreurs = ia_autotest();
  snprintf(ligne, sizeof ligne, "Autotest (%d scenarios) : %d erreur(s) -> %s\r\n",
           MODEL_N_TESTS, ia_erreurs, (ia_erreurs == 0) ? "OK" : "ECHEC");
  serie_ecrire(ligne);

  uint32_t debut = HAL_GetTick();
  for (int i = 0; i < 1000; i++)
    ia_inferer(MODEL_TEST_BRUT[i % MODEL_N_TESTS]);
  ia_duree_us = (float)(HAL_GetTick() - debut);
  texte_decimal(a, sizeof a, ia_duree_us, 0);
  snprintf(ligne, sizeof ligne, "Temps moyen d'une inference : %s us (1000 inferences)\r\n", a);
  serie_ecrire(ligne);

  ia_etat = (ia_erreurs == 0) ? 1 : -3;

  serie_ecrire("\r\n--- Scenarios de reference ---");
  for (int t = 0; t < MODEL_N_TESTS; t++)
  {
    snprintf(ligne, sizeof ligne, "Scenario %d", t + 1);
    afficher_prevision(ligne, MODEL_TEST_BRUT[t]);
  }
}

void MX_X_CUBE_AI_Process(void)
{
  char ligne[96];
  float mesures[MODEL_N_MESURES];

  if (ia_etat == -1 || ia_etat == -2)
    return;

  serie_ecrire("\r\nEntrez : temp_C humidite_% pression_hPa delta_hPa_3h altitude_m (ex : 4 97 880 -2 1100)\r\n> ");
  serie_lire_ligne(ligne, sizeof ligne);

  if (!lire_mesures(ligne, mesures))
  {
    serie_ecrire("Format invalide : 5 nombres separes par des espaces, point comme decimale.\r\n");
    return;
  }
  afficher_prevision("Vos donnees", mesures);
}
