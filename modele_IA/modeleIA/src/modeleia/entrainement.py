"""Entraîne le modèle : uv run python -m modeleia.entrainement"""
import tensorflow as tf

from modeleia import MODELE
from modeleia.donnees import ENTREES, generer


def main():
    tf.keras.utils.set_random_seed(42)
    x, y = generer(100_000, graine=1)
    x_test, y_test = generer(20_000, graine=2)

    normalisation = tf.keras.layers.Normalization()
    normalisation.adapt(x)
    modele = tf.keras.Sequential([
        tf.keras.Input((len(ENTREES),)),
        normalisation,
        tf.keras.layers.Dense(32, activation="relu"),
        tf.keras.layers.Dense(32, activation="relu"),
        tf.keras.layers.Dense(1, activation="sigmoid"),  # probabilité de danger
    ])
    modele.compile(
        optimizer="adam",
        loss="binary_crossentropy",
        metrics=["accuracy", tf.keras.metrics.Precision(name="precision"),
                 tf.keras.metrics.Recall(name="rappel")],
    )
    modele.fit(x, y, validation_split=0.1, epochs=30, batch_size=256, verbose=2)

    print("Test :", modele.evaluate(x_test, y_test, verbose=0, return_dict=True))
    modele.save(MODELE)


if __name__ == "__main__":
    main()
