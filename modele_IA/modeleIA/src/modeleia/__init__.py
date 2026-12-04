import argparse
from pathlib import Path

MODELE = Path(__file__).with_name("danger.keras")


def charger():
    import tensorflow as tf  # lent à importer : seulement si nécessaire

    return tf.keras.models.load_model(MODELE)


def probabilite_danger(modele, pouls, altitude, humidite, pression, co2):
    """Probabilité de danger, entre 0 et 1 (bpm, m, %, hPa, ppm)."""
    import numpy as np

    x = np.array([[pouls, altitude, humidite, pression, co2]], dtype="float32")
    return float(modele(x)[0, 0])


def main() -> None:
    parser = argparse.ArgumentParser(description="Y a-t-il un danger pour l'aventurier ?")
    parser.add_argument("pouls", type=float, help="bpm")
    parser.add_argument("altitude", type=float, help="m")
    parser.add_argument("humidite", type=float, help="%%")
    parser.add_argument("pression", type=float, help="hPa, mesurée sur place")
    parser.add_argument("co2", type=float, help="ppm")
    args = parser.parse_args()

    p = probabilite_danger(charger(), **vars(args))
    print(f"{'DANGER' if p >= 0.5 else 'Pas de danger'} (probabilité de danger : {p:.0%})")
