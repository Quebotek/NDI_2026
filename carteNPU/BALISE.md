# L'algorithme de la balise — navigation à l'estime

Code : [`NDI2026/FSBL/Core/Src/balise.c`](NDI2026/FSBL/Core/Src/balise.c), lancé par le thread de [`sensors.c`](NDI2026/FSBL/NetXDuo/App/sensors.c).

Comme les marins avant le GPS : on part d'un point connu (le camp), on sait dans quelle direction on va et de combien on avance, et on additionne les déplacements.

```
 Gyroscope ──┐                 Podomètre          Baromètre
 (rotation)  ├─► Fusion du cap     │                  │
 Boussole ───┘   (cap en °)        │ (nouveaux pas)   ▼
 (nord)               │            │              Altitude (m)
                      └─────┬──────┘                  │
                            ▼                         │
                Nouvelle position (x, y)              │
                x += L·sin(cap)  y += L·cos(cap)      │
                            │                         │
                            ▼                         │
                 Latitude / longitude  ◄──────────────┘
                            │
                            ▼
     JSON chaque seconde → Ethernet (TCP 5050) → serveur → Postgres → page /qg
                       (en secours : USB → cockpitUSB → carte du QG)
```

## 0. Calibration (au démarrage, 14 s)
- **2 s immobile** : on mesure ce que le gyroscope affiche au repos (son biais) pour le retirer ensuite.
- **2 tours à plat** : le champ magnétique devrait décrire un cercle centré sur 0 ; on mesure le décalage dû au métal de la carte (« hard iron ») pour le corriger.
- Pendant ces tours, on compare boussole et gyroscope : s'ils tournent en sens inverse, la balise corrige seule le sens de la boussole.

## 1. Le cap : gyroscope + boussole (filtre complémentaire)
- Gyroscope : précis à court terme mais il **dérive**. On intègre : `cap = cap − vitesse × dt`, 50 fois par seconde.
- **Compensation d'inclinaison** : on ne prend pas seulement l'axe z du gyroscope, on projette le vecteur rotation sur la **verticale** donnée par l'accéléromètre (pesanteur filtrée). Le cap reste juste même si la carte est tenue penchée (sinon un demi-tour à 45° ne mesurerait que 127°).
- **Biais suivi en continu** : dès que la carte est immobile plus de 2 s, le biais du gyroscope est ré-estimé.
- Boussole : donne le **nord absolu** sans dériver, mais bruitée et sensible au métal.
- Fusion : à chaque mesure (50 fois par seconde), on rapproche le cap de **0,2 %** de ce que dit la boussole, soit une correction lente (constante de temps ≈ 10 s). Le gyro apporte la réactivité, la boussole empêche la dérive.
- Sécurité : la boussole est ignorée si la carte est penchée de plus de 15°, si l'intensité du champ change de plus de 25 % (métal proche, couloirs en béton armé) ou si elle contredit le gyroscope de plus de 20°.

## 2. La distance
Le **podomètre intégré au LSM6DSV16X** détecte les pas à partir de l'accéléromètre. Chaque pas vaut **L = 0,70 m** (réglable).
**Anti-faux-pas** : un pas n'est accepté que si l'accéléromètre bouge vraiment (écart-type de |a| > 0,025 g sur 0,5 s) ; le podomètre est remis à zéro à chaque calibration.

## 3. La position
À chaque pas, on décompose le déplacement :
- vers l'est : `L · sin(cap)`
- vers le nord : `L · cos(cap)`

et on l'ajoute à la position (x, y) en mètres depuis le camp.

## 4. L'altitude
Pression de référence prise au camp ; l'écart de pression donne l'écart d'altitude (formule barométrique, ≈ 1 hPa pour 8 m), lissé par un filtre.

## 5. Les coordonnées GPS
- 1° de latitude ≈ 111,32 km
- 1° de longitude ≈ 111,32 km × cos(latitude)

(Terre assimilée à une sphère : moins de 0,5 % d'erreur, négligeable devant celle du podomètre.)

## La phrase pour le jury
> « Pas de GPS dans le désert ? La balise calcule elle-même sa position : le podomètre du capteur compte les pas, le gyroscope corrigé par la boussole donne la direction, et chaque pas fait avancer l'explorateur de 70 cm dans cette direction. Tout est calculé sur le microcontrôleur ; le PC ne fait qu'afficher. »

## Limites (à annoncer soi-même)
- L'erreur s'accumule avec la distance (quelques % de la distance parcourue) : un GPS servirait à recaler de temps en temps.
- Longueur de pas fixe (les pas raccourcissent en montée).
- La carte doit rester à peu près à plat.
