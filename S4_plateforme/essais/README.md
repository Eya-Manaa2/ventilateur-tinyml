# Essais du 26 décembre 2026, avec la carte et Adafruit IO

Heures locales, sauf les dates des deux fichiers d'historique, qui sont en temps universel (une heure de moins).

| Fichier | Contenu |
|---|---|
| `intervalle_et_delai.csv` | 151 messages reçus de 17:28 à 17:38 : intervalle, et délai carte → page quand il est calculable |
| `commandes.csv` | 6 commandes de pause ou reprise, 6 commandes de seuil : heure du clic et de la réponse |
| `historique_avant.csv`, `historique_apres.csv` | Mesures exportées par la page avant et après son rechargement |
| `port_serie.txt` | Sortie de l'ESP32, une ligne par fenêtre, avec l'heure du PC |
| `etats_port_serie.csv` | Résumé des états à partir de 17:28 |

Le délai carte → page n'est donné que pour 51 messages : les 100 autres correspondaient à plusieurs lignes du port série à la fois.
De 17:18 à 17:20, la rotation est vraiment tombée. L'origine n'a pas été notée : ne pas compter ce passage comme un essai.
