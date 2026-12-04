/* Généré par modeleia.conversion : ne pas modifier à la main. */
#ifndef DANGER_ENTREES_H
#define DANGER_ENTREES_H

#include <math.h>
#include <stdint.h>

#define DANGER_NB_ENTREES 5

/* mesures : pouls, altitude, humidite, pression, co2 (bpm, m, %, hPa, ppm) */
static inline void danger_preparer(const float mesures[DANGER_NB_ENTREES],
                                   int8_t entrees[DANGER_NB_ENTREES]) {
    static const float moyenne[] = {1.19997993e+02f, 3.49750049e+03f, 5.23215446e+01f, 6.68765381e+02f, 2.98519531e+03f};
    static const float ecart_type[] = {5.77664871e+01f, 2.01627795e+03f, 2.74714394e+01f, 1.72116943e+02f, 2.57453345e+03f};
    for (int i = 0; i < DANGER_NB_ENTREES; i++) {
        float v = (mesures[i] - moyenne[i]) / ecart_type[i];
        v = roundf(v / 1.74739882e-02f) + (-29);
        entrees[i] = (int8_t)fmaxf(-128.0f, fminf(127.0f, v));
    }
}

/* Sortie du modèle -> probabilité de danger (0 à 1) */
static inline float danger_probabilite(int8_t sortie) {
    return (sortie - (-128)) * 3.90625000e-03f;
}

#endif
