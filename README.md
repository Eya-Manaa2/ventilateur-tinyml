# Détection d'anomalies sur un mini-ventilateur (TinyML)

Projet IoT, sujet n° 9. **Eya Manaa et Mariem El Fahem.**

Un ESP32 mesure les vibrations d'un petit ventilateur, apprend son fonctionnement normal et signale tout écart. L'analyse se fait sur la carte ; seuls les alertes et un résumé des mesures sont envoyés vers un tableau de bord.

![Montage : ESP32, MPU6050 et ventilateur](S2_capteurs_firmware/montage.jpg)

## Avancement

| Semaine | Contenu | Compte rendu |
|---|---|---|
| S1 | Cahier des charges et architecture | [PDF](S1_cahier_des_charges/S1_cahier_des_charges.pdf) |
| S2 | Capteurs et firmware du nœud | [PDF](S2_capteurs_firmware/S2_capteurs_firmware.pdf) |
| S3 | Communication de bout en bout | [PDF](S3_communication/S3_communication.pdf), [vidéo des messages reçus](S3_communication/captures/reception_messages.mp4) |
| S4 | Plateforme : stockage, tableau de bord, commandes | [PDF](S4_plateforme/S4_plateforme.pdf), [page web](S4_plateforme/tableau_de_bord/index.html), [essais](S4_plateforme/essais/README.md) |
| S5 | IA embarquée et premiers résultats | [PDF](S5_ia_embarquee/S5_ia_embarquee.pdf) |
| S6 | Campagne de mesures, tests et démo | À venir |

## Fonctionnement

Ventilateur → MPU6050 → ESP32 (spectre, puis décision normal ou anomalie) → MQTT → Adafruit IO → tableau de bord

## Premiers résultats

| Situation | Résultat |
|---|---|
| Frottement appuyé d'un papier | 20 fenêtres anormales sur 20, alerte en 1,1 s |
| Fonctionnement normal (essai de test) | 0 fausse alerte sur 20 fenêtres |
| Frottement léger | Non détecté (0 sur 180) |
| Aire sous la courbe ROC, frottement appuyé | 0,99 (autoencodeur seul : 0,90) |
| Données envoyées par heure (calcul) | 0,41 Mo, contre 21,9 Mo pour les données brutes |

Les conditions et les limites sont expliquées dans le compte rendu S5.

## Matériel et câblage

ESP32 Dev Module, MPU6050, ventilateur 5 V de 40 mm, plaque d'essai et fils.

| Composant | Broche | ESP32 |
|---|---|---|
| MPU6050 | VCC | 3V3 |
| MPU6050 | GND | GND |
| MPU6050 | SDA | GPIO 21 |
| MPU6050 | SCL | GPIO 22 |
| Ventilateur | + (rouge) | V5 |
| Ventilateur | - (noir) | GND |

## Mise en route

1. Installer Arduino IDE 2 et la carte « esp32 by Espressif Systems », puis choisir **ESP32 Dev Module**.
2. Pour tester le capteur : ouvrir `S2_capteurs_firmware/code/etape1_lecture_mpu6050`, téléverser, puis lire le port série à 115200 bauds.
3. Pour la détection sans réseau : ouvrir `S5_ia_embarquee/code/etape5_detection_v6`.
4. Pour la version connectée : ouvrir `S3_communication/code/etape6_tableau_de_bord`, installer la bibliothèque **PubSubClient**, copier `secrets_exemple.h` sous le nom `secrets.h` et le remplir.
5. Pour le tableau de bord : télécharger le dossier `S4_plateforme/tableau_de_bord`, ouvrir `index.html` dans un navigateur, puis cliquer sur « Connexion ».

`secrets.h` contient le mot de passe du Wi-Fi et la clé Adafruit IO. Il est exclu du dépôt par `.gitignore`.

Le modèle fourni a été appris sur notre montage. Avec un autre montage, il faut refaire les mesures et l'entraînement (voir `S5_ia_embarquee/README.md`).

## Répartition des tâches

| Partie | Responsable |
|---|---|
| Montage et câblage | Mariem El Fahem |
| Programme de l'ESP32 | Mariem El Fahem |
| Communication (Wi-Fi, MQTT, Adafruit IO) | Les deux |
| Collecte des données et IA | Eya Manaa |
| Tableau de bord | Eya Manaa |
| Campagne de mesures | Les deux |
| Rapport, poster et vidéo | Les deux |
