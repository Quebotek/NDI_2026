CREATE TABLE mesures_capteurs (
    id          bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    date_mesure timestamptz NOT NULL DEFAULT now(),
    altitude    real NOT NULL,     -- m
    humidite    real,              -- % (NULL si le capteur ne repond pas)
    temperature real NOT NULL,     -- °C
    pression    real,              -- hPa
    mag_x       integer NOT NULL,  -- mgauss
    mag_y       integer NOT NULL,
    mag_z       integer NOT NULL,
    pas         integer NOT NULL,  -- depuis le demarrage de la carte
    gyro_x      integer NOT NULL,  -- mdps
    gyro_y      integer NOT NULL,
    gyro_z      integer NOT NULL,
    -- balise : navigation a l'estime (podometre + gyroscope + boussole)
    latitude     double precision,  -- degres
    longitude    double precision,
    pos_x        real,              -- m vers l'est depuis le camp
    pos_y        real,              -- m vers le nord depuis le camp
    cap          real,              -- degres, sens horaire depuis le nord
    en_mouvement boolean,
    boussole     boolean            -- la boussole recale le cap
);
CREATE INDEX ON mesures_capteurs (date_mesure DESC);
