"""Données simulées : il n'existe pas encore de mesures réelles étiquetées."""
import numpy as np

# Ordre des entrées du modèle
ENTREES = ["pouls", "altitude", "humidite", "pression", "co2"]  # bpm, m, %, hPa, ppm


def pression_standard(altitude, pression_mer=1013.25):
    """Pression attendue (hPa) à une altitude donnée (m)."""
    return pression_mer * (1 - altitude / 44330) ** 5.255


def rampe(valeur, debut, fin):
    """0 à `debut`, 1 à `fin`, linéaire entre les deux."""
    return np.clip((valeur - debut) / (fin - debut), 0, 1)


def est_dangereux(pouls, altitude, humidite, pression, co2):
    """Chaque mesure apporte un risque ; il y a danger quand le total atteint 1.

    Seuils indicatifs, à ajuster : ce sont eux que le modèle apprend.
    """
    pression_mer = pression / pression_standard(altitude, 1)
    risque = (
        rampe(pouls, 130, 190)
        + rampe(pouls, 50, 35)
        + rampe(altitude, 2500, 5500)
        + rampe(co2, 1000, 5000)
        + rampe(pression_mer, 1005, 970)  # dépression : mauvais temps
        + 0.3 * rampe(humidite, 70, 100)  # aggrave, mais ne suffit pas seule
    )
    return risque >= 1


def generer(n, graine):
    rng = np.random.default_rng(graine)
    pouls = rng.uniform(20, 220, n)
    altitude = rng.uniform(0, 7000, n)
    humidite = rng.uniform(5, 100, n)
    pression = pression_standard(altitude, rng.uniform(960, 1045, n))
    co2 = np.exp(rng.uniform(np.log(400), np.log(10000), n))
    mesures = (pouls, altitude, humidite, pression, co2)
    x = np.stack(mesures, axis=1).astype("float32")
    return x, est_dangereux(*mesures).astype("float32")
