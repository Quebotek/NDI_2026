/**
 * @file sensors.c
 * @brief Balise de l'explorateur : capteurs du shield X-NUCLEO-IKS4A1 + télémétrie TCP
 *
 * Le thread capteurs fait tourner la navigation à l'estime de balise.c
 * (podomètre + gyroscope + boussole + baromètre, I2C1 sur D14/D15) et envoie
 * chaque seconde la position et les mesures au serveur (MSG_TELEMETRY, JSON).
 *
 * Au démarrage : poser la carte immobile 2 s, puis lui faire faire 2 tours
 * à plat (calibration de la boussole, ~12 s). LED verte = calibration finie.
 * Commande serveur « calibrate » : recalibration ; « calibrate reset » : retour au camp.
 */

#include "sensors.h"
#include "../../../TCP_Protocol/tcp_protocol.h"
#include "balise.h"
#include "meteo.h"
#include "LcdI2C.h"
#include "AllumeLed.h"
#include "main.h"
#include "tx_api.h"
#include <stdio.h>

#define SEND_PERIOD_MS  1000u   /* une trame de télémétrie par seconde */

static TX_THREAD sensors_thread;
static ULONG sensors_thread_stack[2048];  /* 8 Ko : calculs flottants + snprintf */

/* Remplace la version HAL_Delay (faible) de balise.c : on rend la main
   à ThreadX pour que le réseau continue de tourner pendant les attentes. */
void balise_delay_ms(uint32_t ms) {
    ULONG ticks = (ULONG)((ms * TX_TIMER_TICKS_PER_SECOND + 999u) / 1000u);
    tx_thread_sleep(ticks ? ticks : 1);
}

/* Arrondi d'un flottant en entier mis à l'échelle (printf de newlib-nano sans flottants) */
static long scaled(double v, double scale) {
    double s = v * scale;
    return (long)(s >= 0.0 ? s + 0.5 : s - 0.5);
}

/* Écran : les mesures défilent en haut (3 s chacune), prévision à 3 h en bas
   ("!" risque modéré, "!!" élevé) */
static void afficher_ecran(const BaliseData *d, const Prevision *p) {
    static const char *const TYPES[] = { "Temps stable", "Brouillard", "Pluie", "Neige", "Orage" };
    static const char *const NIVEAUX[] = { "", " !", " !!" };
    char ligne[40], hum[8] = "--";
    long t = scaled(d->temperature, 10.0), ta = t < 0 ? -t : t;

    switch ((HAL_GetTick() / 3000u) % 3u) {
    case 0:
        if (d->humidity >= 0.0f) snprintf(hum, sizeof(hum), "%ld", scaled(d->humidity, 1.0));
        snprintf(ligne, sizeof(ligne), "%s%ld.%ldC  Hum %s%%", t < 0 ? "-" : "", ta / 10, ta % 10, hum);
        break;
    case 1:
        snprintf(ligne, sizeof(ligne), "%ldhPa  %ldm", scaled(d->pressure, 1.0), scaled(d->altitude, 1.0));
        break;
    default:
        snprintf(ligne, sizeof(ligne), "Pas %lu Cap %ld", (unsigned long)d->steps, scaled(d->heading, 1.0) % 360);
    }
    LCD_Ligne(0, ligne);
    if (p) snprintf(ligne, sizeof(ligne), "3h: %s%s", TYPES[p->type], NIVEAUX[p->niveau]);
    else snprintf(ligne, sizeof(ligne), "3h: indisponible");
    LCD_Ligne(1, ligne);
}

static void send_telemetry(void) {
    BaliseData d;
    char hum[16];
    char meteo[48] = "";  /* absent si pas de prévision */
    char json[448];
    Prevision p;

    balise_get_data(&d);
    afficherNiveau(d.temperature);
    if (d.humidity >= 0.0f) snprintf(hum, sizeof(hum), "%lde-2", scaled(d.humidity, 100.0));
    else snprintf(hum, sizeof(hum), "null");

    int prevu = meteo_prevoir(&d, &p);
    afficher_ecran(&d, prevu ? &p : NULL);
    if (prevu)
        snprintf(meteo, sizeof(meteo), ",\"mtyp\":%d,\"mniv\":%d,\"mrisk\":%d", p.type, p.niveau, p.risque);

    /* "2350e-2" est un nombre JSON valide : 23.50 */
    snprintf(json, sizeof(json),
             "{\"alt\":%lde-2,\"hum\":%s,\"temp\":%lde-2,\"pres\":%lde-2,"
             "\"mag\":[%ld,%ld,%ld],\"steps\":%lu,\"gyro\":[%ld,%ld,%ld],"
             "\"lat\":%lde-7,\"lon\":%lde-7,\"x\":%lde-2,\"y\":%lde-2,\"hdg\":%lde-1,"
             "\"mov\":%d,\"magok\":%d%s}",
             scaled(d.altitude, 100.0), hum, scaled(d.temperature, 100.0), scaled(d.pressure, 100.0),
             (long)d.mag[0], (long)d.mag[1], (long)d.mag[2], (unsigned long)d.steps,
             (long)d.gyro[0], (long)d.gyro[1], (long)d.gyro[2],
             scaled(d.lat, 1e7), scaled(d.lon, 1e7), scaled(d.x, 100.0), scaled(d.y, 100.0),
             scaled(d.heading, 10.0), d.moving, d.compass, meteo);
    TCP_SendTelemetry(json);  /* sans effet si le serveur n'est pas connecté */
}

/* Commande MSG_CMD_CALIBRATE reçue du serveur (thread TCP) : exécutée par le thread capteurs */
static void on_calibrate(uint8_t *payload, uint16_t len) {
    if (len > 0 && (payload[0] == 'r' || payload[0] == 'R')) balise_command('r');  /* "reset" */
    else balise_command('c');
}

static VOID sensors_thread_entry(ULONG thread_input) {
    (void)thread_input;

    AllumeLed_Init();
    meteo_init();
    LCD_Init();
    LCD_Ligne(0, "Pose a plat 3 s,");
    LCD_Ligne(1, "puis 2 tours");
    balise_set_serial(1);  /* le cockpit USB (Web Serial) reste utilisable en secours */
    balise_init();         /* capteurs + calibration */

    uint32_t last_send = HAL_GetTick();
    while (1) {
        balise_loop();     /* cadencée à 20 ms en interne */
        uint32_t now = HAL_GetTick();
        if (now - last_send >= SEND_PERIOD_MS) {
            last_send = now;
            send_telemetry();
        }
        tx_thread_sleep(1);  /* 10 ms */
    }
}

void Sensors_Init(void) {
    /* Seule la calibration est gérée ici : si un autre module enregistre
       infer/config, l'appel doit aussi passer on_calibrate. */
    TCP_RegisterCallbacks(NULL, NULL, on_calibrate);

    if (tx_thread_create(&sensors_thread, "Sensors Thread", sensors_thread_entry, 0,
                         sensors_thread_stack, sizeof(sensors_thread_stack),
                         12, 12, TX_NO_TIME_SLICE, TX_AUTO_START) != TX_SUCCESS) {
        printf("[-] Capteurs: erreur creation thread\r\n");
    }
}
