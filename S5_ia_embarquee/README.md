# Données et entraînement du modèle

Mesures du 25 décembre 2026. Chaque fichier CSV contient des fenêtres de 512 mesures à 1000 Hz : `window,ax,ay,az` (en g).

## Données (`donnees/`)

| Fichiers | Situation | Usage |
|---|---|---|
| b01, b03, b05, b10, b12 | Normal | Réglage du modèle |
| b15, b16 | Normal | Contrôle |
| b08 | Normal, pendant le démarrage du ventilateur | Exclu du réglage |
| b02, b04, b06 | Frottement léger | Non détecté |
| b14, b17 | Frottement appuyé | Ont servi à choisir la méthode |
| b07 | Ventilateur bloqué | A servi à choisir la méthode |
| c1, c2, c3 | Ventilateur ralenti | Ont servi à choisir la méthode |
| **b18** | **Normal** | **Test, seuils figés avant la mesure** |
| **b19** | **Frottement appuyé** | **Test, seuils figés avant la mesure** |

`b07_ventilateur_bloque.csv` s'appelait `b07_balourd_ventilo_arrete_invalide.csv` pendant la collecte : c'est ce nom qui figure dans `journaux/journal_collecte.txt`. L'essai visait un déséquilibre, mais le ventilateur s'est bloqué. Deux essais ratés du même type, cités dans ce journal, ne sont pas fournis.

## Refaire les calculs

Python 3 et NumPy suffisent. Depuis le dossier `entrainement/` :

```
python evalue_v6.py ../donnees/b18_normal.csv ../donnees/b19_frottement_appuye.csv
python export_v6.py
python courbe_roc.py
python octets_energie.py
```

- `evalue_v6.py` applique le modèle de l'ESP32 à des fichiers de mesures.
- `export_v6.py` recalcule les seuils et la validation croisée, puis écrit `model_data.h`. Il part de `modele_base_v5.h`, qui contient les poids du réseau.
- `courbe_roc.py` calcule les courbes ROC en validation croisée et l'effet du seuil, puis écrit `roc_points.csv`.
- `octets_energie.py` compare données brutes, messages actuels et alertes seules : octets calculés, énergie estimée.
- `export_v4.py` a entraîné ces poids : `python export_v4.py sortie`.

## Journaux (`journaux/`)

- `journal_collecte.txt` : heure et contrôle de chaque essai, date de gel des seuils.
- `demo_papier_et_normal.txt` et `demo_ruban_sous_pale.txt` : sortie série de l'ESP32 pendant les démonstrations.
