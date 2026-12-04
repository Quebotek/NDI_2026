"""Convertit le modèle pour le NPU du STM32N6 : uv run python -m modeleia.conversion

Le NPU calcule en entiers 8 bits. La normalisation reste hors du modèle (sinon
CO2 et pouls partageraient la même échelle) : elle est faite en C par danger_entrees.h.
"""
import numpy as np
import tensorflow as tf

from modeleia import MODELE, charger
from modeleia.donnees import ENTREES, generer

TFLITE = MODELE.with_name("danger_int8.tflite")
ENTETE = MODELE.with_name("danger_entrees.h")


def tableau_c(valeurs):
    return "{" + ", ".join(f"{v:.8e}f" for v in valeurs) + "}"


def main():
    normalisation, *couches = charger().layers
    x, _ = generer(2_000, graine=3)
    x = normalisation(x).numpy()

    # Taille de lot fixe : demandée par les outils de ST
    reseau = tf.keras.Sequential([tf.keras.Input((len(ENTREES),), batch_size=1), *couches])
    convertisseur = tf.lite.TFLiteConverter.from_keras_model(reseau)
    convertisseur.optimizations = [tf.lite.Optimize.DEFAULT]
    convertisseur.representative_dataset = lambda: ([ligne[None]] for ligne in x)
    convertisseur.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    convertisseur.inference_input_type = tf.int8
    convertisseur.inference_output_type = tf.int8
    tflite = convertisseur.convert()
    TFLITE.write_bytes(tflite)

    interpreteur = tf.lite.Interpreter(model_content=tflite)
    echelle, zero = interpreteur.get_input_details()[0]["quantization"]
    echelle_sortie, zero_sortie = interpreteur.get_output_details()[0]["quantization"]
    moyenne = np.ravel(normalisation.mean)
    ecart_type = np.sqrt(np.ravel(normalisation.variance))
    ENTETE.write_text(f"""\
/* Généré par modeleia.conversion : ne pas modifier à la main. */
#ifndef DANGER_ENTREES_H
#define DANGER_ENTREES_H

#include <math.h>
#include <stdint.h>

#define DANGER_NB_ENTREES {len(ENTREES)}

/* mesures : {", ".join(ENTREES)} (bpm, m, %, hPa, ppm) */
static inline void danger_preparer(const float mesures[DANGER_NB_ENTREES],
                                   int8_t entrees[DANGER_NB_ENTREES]) {{
    static const float moyenne[] = {tableau_c(moyenne)};
    static const float ecart_type[] = {tableau_c(ecart_type)};
    for (int i = 0; i < DANGER_NB_ENTREES; i++) {{
        float v = (mesures[i] - moyenne[i]) / ecart_type[i];
        v = roundf(v / {echelle:.8e}f) + ({zero});
        entrees[i] = (int8_t)fmaxf(-128.0f, fminf(127.0f, v));
    }}
}}

/* Sortie du modèle -> probabilité de danger (0 à 1) */
static inline float danger_probabilite(int8_t sortie) {{
    return (sortie - ({zero_sortie})) * {echelle_sortie:.8e}f;
}}

#endif
""")
    print(f"{TFLITE.name} : {len(tflite)} octets")


if __name__ == "__main__":
    main()
