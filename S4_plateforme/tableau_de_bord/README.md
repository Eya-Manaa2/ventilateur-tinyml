# Tableau de bord du ventilateur

Ouvrir `index.html` dans Chrome ou Edge. La page démarre avec des **données simulées**. Le bouton « Connexion » la relie à Adafruit IO. La clé se tape dans la page : ne jamais l'écrire dans un fichier du projet.

## Chaîne

ESP32 → MQTT (TLS, port 8883) → Adafruit IO → MQTT WebSocket (port 443) → tableau de bord. L'historique est lu par l'API HTTP d'Adafruit IO.

## Flux Adafruit IO

| Flux | Sens | Contenu | Rythme |
|---|---|---|---|
| `ventilateur-mesures` | ESP32 → page | JSON décrit plus bas, moins de 1024 octets | toutes les 4 s, soit 15 par minute, et aussitôt si l'état change |
| `ventilateur-indice` | ESP32 → page | nombre : maximum de l'indice sur la minute | 1 par minute |
| `ventilateur-etat` | ESP32 → page | `ETAT` ou `ANOMALIE:critere` | à chaque changement d'état |
| `ventilateur-commandes` | page → ESP32 | `{"surveillance":true}` ou `{"seuil":1.25}` | à la demande |

L'offre gratuite accepte 30 données par minute, limite à ne pas dépasser même si l'état change souvent.

## Message `ventilateur-mesures`

| Champ | Sens |
|---|---|
| `e` | `NORMAL`, `ANOMALIE`, `DEMARRAGE`, `CAPTEUR` ou `PAUSE` |
| `c` | critère le plus dépassé si anomalie : `rotation`, `enveloppe` ou `autoencodeur`, sinon vide |
| `r` | manque de rotation = 10^(ROT_THRESHOLD − rotLog) |
| `v` | plage de vibration = maximum sur 96 bandes de 10^(feat − ENV_MAX) |
| `a` | autoencodeur = erreur / AE_THRESHOLD |
| `i` | indice = maximum de `r`, `v`, `a` ; mesure anormale si `i` > `s` |
| `s`, `on` | seuil et surveillance (1 ou 0) appliqués : servent d'accusé de réception des commandes |
| `f`, `g` | fréquence dominante (Hz), vibration efficace (g) |
| `q`, `ms` | votes sur 5, temps de calcul (ms) |
| `x` | axe montré : celui de la bande la plus proche de sa limite |
| `b`, `m` | 32 valeurs entières : 100 × feat et 100 × ENV_MAX pour cet axe |

Avec `s` = 1, la décision est la même que dans `etape5_detection_v6`.
