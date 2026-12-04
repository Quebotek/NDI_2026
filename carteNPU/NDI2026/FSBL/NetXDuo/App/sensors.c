/**
 * @file sensors.c
 * @brief Envoi périodique des mesures des capteurs au serveur (télémétrie TCP)
 */

#include "sensors.h"
#include "../../../TCP_Protocol/tcp_protocol.h"
#include "main.h"
#include "nx_api.h"
#include <stdio.h>
#include <stdlib.h>

#define SEND_PERIOD     (2 * NX_IP_PERIODIC_RATE)  /* 2 secondes */

/* Valeurs entières : le printf de newlib-nano ne gère pas les flottants */
typedef struct {
    int altitude;       /* cm */
    int humidity;       /* 0,01 % */
    int temperature;    /* 0,01 °C */
    int magneto[3];     /* mgauss (x, y, z) */
    int steps;          /* nombre de pas depuis le démarrage */
    int gyro[3];        /* mdps (x, y, z) */
} SensorData_t;

static TX_THREAD sensors_thread;
static ULONG sensors_thread_stack[1024];  /* 4KB */
static unsigned int seed;

static int random_between(int min, int max) {
    return min + rand_r(&seed) % (max - min + 1);
}

/* TODO: remplacer les valeurs aléatoires par la lecture des vrais capteurs */
static void read_sensors(SensorData_t *data) {
    data->altitude = random_between(20000, 30000);
    data->humidity = random_between(3000, 7000);
    data->temperature = random_between(-500, 3000);
    data->steps += random_between(0, 4);
    for (int i = 0; i < 3; i++) {
        data->magneto[i] = random_between(-500, 500);
        data->gyro[i] = random_between(-10000, 10000);
    }
}

static VOID sensors_thread_entry(ULONG thread_input) {
    static SensorData_t data;
    char json[256];

    (void)thread_input;
    seed = HAL_GetTick();

    while (1) {
        read_sensors(&data);
        /* "2350e-2" est un nombre JSON valide : 23.50 */
        snprintf(json, sizeof(json),
                 "{\"alt\":%de-2,\"hum\":%de-2,\"temp\":%de-2,"
                 "\"mag\":[%d,%d,%d],\"steps\":%d,\"gyro\":[%d,%d,%d]}",
                 data.altitude, data.humidity, data.temperature,
                 data.magneto[0], data.magneto[1], data.magneto[2], data.steps,
                 data.gyro[0], data.gyro[1], data.gyro[2]);
        TCP_SendTelemetry(json);  /* sans effet si le serveur n'est pas connecté */
        tx_thread_sleep(SEND_PERIOD);
    }
}

void Sensors_Init(void) {
    if (tx_thread_create(&sensors_thread, "Sensors Thread", sensors_thread_entry, 0,
                         sensors_thread_stack, sizeof(sensors_thread_stack),
                         12, 12, TX_NO_TIME_SLICE, TX_AUTO_START) != TX_SUCCESS) {
        printf("[-] Capteurs: erreur creation thread\r\n");
    }
}
