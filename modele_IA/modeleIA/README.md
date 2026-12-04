# Détection de danger

Petit modèle TensorFlow qui estime si un aventurier est en danger à partir de son pouls,
de l'altitude, de l'humidité, de la pression et du CO2.

> **Pour une démo seulement.** Le modèle a appris sur des données simulées, avec des seuils
> indicatifs sans validation médicale.

## Utiliser

Il faut [uv](https://docs.astral.sh/uv/), qui installe le reste. Dans ce dossier :

```bash
uv run modeleia 75 250 50 985 600
```

Dans l'ordre : pouls (bpm), altitude (m), humidité (%), pression mesurée sur place (hPa), CO2 (ppm).

Depuis Python :

```python
from modeleia import charger, probabilite_danger

modele = charger()
probabilite_danger(modele, pouls=75, altitude=250, humidite=50, pression=985, co2=600)  # de 0 à 1
```

## Changer les seuils

Modifier `est_dangereux` dans [donnees.py](src/modeleia/donnees.py), puis réentraîner :

```bash
uv run python -m modeleia.entrainement
```

## Convertir pour la carte

```bash
uv run python -m modeleia.conversion
```

Cela crée deux fichiers dans `src/modeleia` : `danger_int8.tflite`, le modèle en entiers 8 bits,
et `danger_entrees.h`, le code C qui prépare ses entrées et lit sa sortie. Il reste à compiler le
modèle avec ST Edge AI et à l'appeler depuis le firmware : il n'a pas encore tourné sur la carte.

## Résultats

Sur 20 000 cas simulés, dont 78 % de dangers :

| | Original | Converti en 8 bits |
|---|---|---|
| Bonnes réponses | 98,0 % | 97,9 % |
| Dangers détectés | 98,9 % | 99,2 % |
| Fausses alertes | 4,9 % | 7,0 % |
