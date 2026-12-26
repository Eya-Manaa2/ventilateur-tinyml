"""Octets par heure et estimation de l'energie d'emission : donnees brutes, messages actuels, alertes seules.

Octets = paquets MQTT PUBLISH (en-tete, sujet, contenu). Le chiffrement TLS et TCP/IP ne sont pas comptes.
Energie = ESTIMATION, pas une mesure : emission a 1 Mbit/s, 240 mA sous 3,3 V (fiche technique ESP32 v5.3, tableau 5-4)."""
NOM = 8                  # longueur du nom de compte Adafruit IO dans le sujet
MESURE = 418             # taille moyenne du JSON (message.h) recalculee sur les 100 fenetres de b15, b16, b18
ALERTES = 10             # hypothese : 10 anomalies par heure


def paquet(flux, contenu):
    reste = 2 + NOM + len("/feeds/") + len(flux) + contenu
    return 1 + (1 if reste < 128 else 2) + reste


fenetres = 3600 * 1000 / 512
cas = {
    "donnees brutes": fenetres * paquet("ventilateur-mesures", 512 * 3 * 2),
    "messages actuels": 900 * paquet("ventilateur-mesures", MESURE) + 60 * paquet("ventilateur-indice", 4),
    "alertes seules": ALERTES * (paquet("ventilateur-etat", len("ANOMALIE:enveloppe"))
                                 + paquet("ventilateur-etat", len("NORMAL"))) + 120 * 2,   # + maintien de connexion
}
for nom, o in cas.items():
    print("%-17s %12.0f octets/h   brut / ce cas = %8.0f   emission %8.3f J/h" % (
        nom, o, cas["donnees brutes"] / o, o * 8 / 1e6 * 0.240 * 3.3))
print("processeur seul, 30 a 68 mA : %.0f a %.0f J/h" % (0.030 * 3.3 * 3600, 0.068 * 3.3 * 3600))
print("dont calcul local, 24,6 ms par fenetre, au plus : %.0f J/h" % (fenetres * 0.0246 * 0.068 * 3.3))
