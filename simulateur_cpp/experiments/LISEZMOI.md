# Expériences : organisation (mise à jour du 25/11)

```
experiments/
  run_nuit.bat            série de la nuit (série L + fin de la série K), voir plus bas
  run_M.bat               série M : pénalité pour reculer plus qu'avancer (config finale M_D_cam_t180)
  run_final.bat           preuves des Tasks 3 à 5 sur la config finale (croisement, mutation, tournoi, population)
  run_P.bat               série P : plaque évolutive (forme de la plaque dans le génome)
  run_N.bat               série N : NEAT (la structure du réseau évolue aussi)
  run_Q.bat               série Q + N2 : plaque évoluée (graine 4 de P) fixée, pour D (10 graines) et NEAT réglé
  run_task67.bat          ÉVALUATION FINALE (pas d'évolution) : jeu de test, courbes, scénarios, lésions, robustesse -> results/final
  robustesse/             3 arènes modifiées (trous déplacés, T déplacé, les deux) pour tester le robot final sans le réévoluer
  serie_M/ serie_P/ serie_N/   configs de ces séries
  serie_K/                configs de la série K (IR « illimités », physique 2, archis B, C, D) + ses scripts run_K*.bat
  serie_L/                réglages autour de la config finale (un seul paramètre changé à la fois)
  archive/physique1/      toutes les expériences E1 à J (physique 1, avec le bug de contact) + run_all.bat
  archive/physique2_essais/  premiers essais en physique 2 (H_B_phys2, ...)
  archive/brouillons/     anciennes configs de travail
results/                  même rangement : serie_K/, serie_L/, archive/ (archive/ reste sur le PC, hors du repo git)
```

Les scripts se lancent depuis n'importe où (ils se placent eux-mêmes dans `simulateur_cpp`).

**Configuration finale (candidate)** : `serie_K/K_D_cam_t180` = architecture D (Jordan + 2 nœuds mémoire),
caméra, 8 IR « illimités », physique 2, épisodes de 180 s, une population de 50, tournoi k = 3,
croisement par blocs R1, mutation taux 0,1 / σ 0,2, fitness v2, 450 générations.
Meilleur robot : `results/serie_K/K_D_cam_t180_mix` (graine 6 construite à partir des 5 champions).

## Série de la nuit (`run_nuit.bat`, ~8-9 h)

| Ordre | Pour | Runs | Ce qui change par rapport à K_D_cam_t180 |
|---|---|---|---|
| 1 | Task 3 | `L_D_noX`, graines 1-5 | sans croisement (X0) |
| 2 | Task 4 | `L_D_rate005`, `L_D_rate02`, `L_D_sigma01`, `L_D_sigma04`, graines 1-3 | un seul réglage de mutation |
| 3 | Task 6 | `K_D_cam_t180`, graines 6-10 | rien : 10 graines pour la config finale |
| 4 | contrôle | `K_D_cam_t180_cont` | le champion D seul continue 450 générations (même budget que le mélange) |
| 5 | Task 5 | `L_D_k2`, `L_D_k5`, graines 1-3 | taille du tournoi |

Puis évaluation sur les 100 dispositions d'analyse (700000-700099) à 60 s et 180 s
(`results/serie_L/L_eval`, `results/serie_K/K_eval`) et figures (`results/serie_L/task*.png`).
Le **jeu de test tenu à part** de la Task 6 n'est pas utilisé : il est réservé au robot final.

## Série M (`run_M.bat`) : pénalité pour reculer plus qu'avancer

Constat (25/11) : 36 des 52 robots finaux des séries K et L roulent surtout en **marche arrière**
(l'exploration était récompensée quel que soit le sens ; le dos est rond et glisse sur les murs,
et les IR arrière voient loin depuis la série K). Aucun ne dépasse 28 % de seaux sortis : la caméra
et la plaque sont à l'avant. Correction (fitness) : terme `reverse` = max(0, d_arrière − d_avant) /
(d_arrière + d_avant), d'après l'odométrie des roues, pénalisé avec le poids `w_reverse` = 0,5 à
toutes les étapes. Reculer reste gratuit tant que le robot avance au moins autant ; 0,5 garde la
sortie de l'arène (−1) comme pire résultat. `evaluate` donne aussi `seconds_reversing`,
`distance_forward` et `distance_backward`.

| Ordre | Runs | Durée |
|---|---|---|
| 1 | `M_D_cam_t180`, graines 1-10 | ~3 h |
| 2 | son mélange (graine 6) | ~20 min |
| 3 | `M_B_cam_t180`, `M_C_cam_t180`, graines 1-5 | ~3 h |

## Série P (`run_P.bat`) : plaque évolutive

`P_D_cam_t180_plate` = config finale + 2 gènes en fin de génome (clé `evolve_plate`) : longueur de la
plaque 0-40 cm (0 = pas de plaque) et pliage 0-180° (plate à demi-cercle ; au-delà ce serait une pince,
interdit). Formes de départ tirées sur toute la plage ; fitness et étapes inchangées ; mêmes dispositions
que la série M. `best_genome.txt` donne la plaque en clair (`plate 0.171 133.7`), `evaluate` et l'appli
l'utilisent. Figure : `tools/plot_plate.py`.

## Série N (`run_N.bat`) : NEAT

`N_NEAT_cam_t180` = config finale, mais la structure du réseau évolue (`src/neat.cpp`, clés `"arch": "NEAT"`,
`"algorithm": "neat"`, paramètres `neat_*`) : départ minimal (entrées et biais reliés aux 2 roues), ajout de
connexions et de nœuds, numéros d'innovation, croisement aligné, espèces avec partage de fitness, connexions
récurrentes permises. Même budget (50 x 450), même fitness, mêmes étapes, mêmes dispositions. Le génome NEAT
est aplati en liste de nombres lue par `ctrl::Controller` (Arch::NEAT) : `evaluate` et l'appli marchent tels
quels. Figure : `tools/plot_neat.py` (espèces, nœuds cachés, connexions).

## Série Q et N2 (`run_Q.bat`) : la plaque évoluée, fixée

Plaque de la meilleure graine de P (graine 4) : 16,3 cm, pliée à 35,5° (presque plate), fixée dans la config.
`layout_footprint` = celle du robot de référence : les dispositions sont EXACTEMENT celles de la série M
(comparaison appariée plaque manuelle / plaque évoluée).
- `Q_D_cam_t180_plate4` : config finale D avec cette plaque, 10 graines, + mélange des 5 meilleures
  (`evolve --init-from-top 5 DOSSIER` : choisies sur la validation).
- `N2_NEAT_cam_t180_plate4` : NEAT réglé pour NEAT (150 individus x 750 générations = 5 fois le budget,
  mutations de structure plus rares, 10 espèces, sélection 20 %, stagnation 30), même plaque, 5 graines.

---

# Historique
# Expériences de la Task 3

Un fichier `.json` par condition (section 4.5 du rapport). Chaque fichier contient **tous** les
paramètres : la section `simulator` (copie de `config_example.json`) et la section `ea`
(sélection, croisement, mutation provisoire, budget, graines de validation).

| Fichier | Expérience |
|---|---|
| `E1_truncation.json`, `E1_tournament.json` | E1 : troncature contre tournoi, sans croisement, archi B |
| `E1A_*.json`, `E1C_*.json` | E1 refait en archi A et en archi C (seule l'archi change) |
| `E2_<sélection>_<croisement>.json` (6 fichiers) | E2 : croisements X1 / X2 / X3 en archi B, avec **les deux** sélections (X0 = E1). Couvre aussi E3 (interaction sélection × croisement) |
| `E4_C_without_R2.json`, `E4_C_with_R2.json` | E4 : archi C, croisement X3, règle R2 ou non (tournoi) |
| `E5_A_uniform_gene.json` | E5 : archi A avec croisement X1 (X0 = `E1A_tournament`) |
| `F2_A.json`, `F2_B.json`, `F2_C.json` | **Fitness v2** (section 3.10) : tournoi, croisement par blocs + R1 + R2, archis A, B, C. Demande le code de la fitness v2 |
| `G_A.json`, `G_B.json`, `G_C.json` | Comme F2, mais les **deux IR avant** deviennent des capteurs longue portée à faisceau étroit : ±35° (au lieu de ±15°), 2 m (au lieu de 0,2 m), faisceau ±1° (au lieu de ±10°) |
| `H_A.json`, `H_B.json`, `H_C.json` | Comme G, mais **450 générations** (×3), lancés avec **10 graines** |
| `I_B.json` | **Modèle en îles**, archi B : 5 îles de 50 individus, 450 générations ; toutes les 10 générations, chaque île reçoit une copie du meilleur de chacune des autres. Un run de I_B coûte autant que 5 runs de H_B. 5 graines |
| `I50_B.json` | Comme I_B, mais migration **toutes les 50 générations** (à 50, 100, … 400) : les îles restent séparées plus longtemps. 5 graines |
| `I50_B_nocam.json` | **Ablation** : exactement I50_B, mais la caméra à seaux est débranchée (elle vaut toujours 0) ; même réseau à 11 entrées, même fitness. 5 graines |
| `_old\` | anciennes versions remplacées, à supprimer quand tu veux |

**Regarder un robot G dans l'appli :** il faut lui donner les mêmes capteurs avec `--config`, sinon il
roule avec les anciens IR :
`out\build\x64-release\SimulateurER.exe --config experiments\G_B.json --genome-file results\G_B\seed_1\best_genome.txt`

**Attention :** E1 à E5 ont été lancés avec la **fitness v1** (5 étapes). Une fois `fitness.cpp` passé en v2,
ne supprime pas leurs résultats : les relancer donnerait des runs avec la fitness v2.

## Tout lancer d'un coup

Double-clic sur `experiments\run_all.bat` (après avoir généré la configuration **x64-Release**).
Il lance toutes les conditions (5 graines chacune, 10 pour H), saute celles qui sont déjà finies, puis fait
toutes les figures dans `results\`. On peut l'arrêter (Ctrl+C) et le relancer plus tard : il reprend
où il s'était arrêté.

## Lancer une condition (5 graines)

Dans Visual Studio, choisir la configuration **x64-Release** (en Debug, c'est beaucoup plus lent),
générer, puis dans un terminal (Affichage > Terminal) depuis le dossier `simulateur_cpp` :

```
out\build\x64-release\evolve.exe --config experiments\E1_tournament.json --out results\E1_tournament --seeds 1-5
out\build\x64-release\evolve.exe --config experiments\E1_truncation.json --out results\E1_truncation --seeds 1-5
```

Chaque graine écrit dans `results\<condition>\seed_<s>\` : `params.json`, `generations.csv`,
`population.csv`, `best_genome.txt`. Tous les cœurs du PC sont utilisés (`--threads N` pour en
laisser libres). La graine `s` d'une condition voit les mêmes dispositions que la graine `s` des
autres conditions (graines appariées).

## Figures

```
python tools\plot_compare.py results\E1_truncation results\E1_tournament --out results\E1.png
python tools\plot_lineages.py results\E1_tournament\seed_1
python tools\plot_lineages.py results\E1_tournament\seed_1 --refound-every 20
```

- `plot_compare.py` : courbes médiane + bande interquartile (M1 validation, M2 étape, M3 diversité,
  familles) et boîte à moustaches de M1 en fin de run, plus un tableau avec le test de Mann-Whitney
  (`E1_table.md`).
- `plot_lineages.py` : le schéma des familles (Muller plot). Sans croisement, tout le monde descend
  d'un seul ancêtre au bout de quelques dizaines de générations : `--refound-every 20` refonde des
  familles toutes les 20 générations (chaque ligne blanche) pour voir la dynamique pendant tout le run.

## Physique 1 et physique 2 (`contact_max_move`)

Toutes les runs jusqu'à `I50_B_nocam` et `J_B_nocam_ir12` ont été faites avec la **physique 1**
(`"contact_max_move": 0` dans leurs configs, pour qu'elles restent reproductibles à l'identique).
Elle avait un bug de contact : en un pas de 0,05 s, la corne de la plaque (8 mm d'épaisseur) pouvait
sauter par-dessus le bout d'un mur (bord d'une ouverture), et la correction renvoyait alors le robot
de 2 à 8 cm d'un coup (« téléportation »). En pratique les ouvertures étaient fermées pour le robot :
ce bug le renvoyait dans l'arène, et les robots évolués s'en servaient.

**Physique 2** (`"contact_max_move": 0.002`, valeur par défaut du simulateur) :
- près d'un mur, le pas est découpé en sous-pas pour qu'aucun point du robot ne bouge de plus de 2 mm
  entre deux résolutions de contact : la plaque ne peut plus traverser le bout d'un mur ;
- une rotation qui pousse le robot **de côté** contre un obstacle fixe (bout de mur, seau coincé
  contre un mur) ne peut le faire glisser que de 3 mm par pas (`contact_max_skid`, roues qui patinent) ;
  au-delà, la suite de la rotation est bloquée pour ce pas. Repoussé **vers l'arrière** (mur en face),
  le robot peut pivoter contre le mur.
- Première version (`contact_max_skid: 0`, rotation toujours bloquée) : piège. Un robot accroché au
  bout d'un mur restait coincé des minutes (le réseau, sans mémoire, redonne la même commande).
  Les runs `H_B_phys2` du 23/11 ont été faites avec cette version : à refaire.
- Résultat : aucun déplacement de plus de ~1,5 cm par pas (avant : jusqu'à 8 cm). Environ 1,5 fois
  plus lent à entraîner.

Les robots de la physique 1 ne marchent plus en physique 2 (ex. I50_B à 180 s : 62-82 % de seaux
sortis -> 18-48 %, et ils sortent souvent de l'arène) : il faut les réentraîner. Les configs `*_phys2`
sont les mêmes expériences avec la physique 2.

## Série K (23/11) : IR « illimités », physique 2, architectures B, C, D

Nouvelle lecture de la fiche (« 8 proximity/IR sensors around the body, returning distance to walls
and buckets (noisy) », aucune portée donnée) : les 8 IR voient jusqu'à 2,83 m (diagonale de
l'arène), faisceau ±1°, à ±15°, ±45°, ±90°, ±150°. Un rayon qui passe par une ouverture lit 0.

| Config | Archi | Caméra | Épisodes |
|---|---|---|---|
| `K_B_cam_t60` / `K_B_nocam_t60` | B | avec / sans | 60 s |
| `K_B_cam_t180` / `K_B_nocam_t180` | B | avec / sans | 180 s |
| `K_C_cam_t180` / `K_C_nocam_t180` | C (Elman) | avec / sans | 180 s |
| `K_D_cam_t180` / `K_D_nocam_t180` | D (Jordan + 2 nœuds mémoire) | avec / sans | 180 s |

« Sans caméra » : la caméra n'est plus une entrée du réseau (`camera_input: false`).
Architecture D : la couche cachée lit aussi, au pas précédent, les 2 commandes de roues et 2 nœuds
mémoire (sorties qui ne commandent rien et que l'évolution utilise comme elle veut).

Tout lancer : `experiments\run_K.bat` (environ 15 h ; relançable, les graines finies sont sautées).
Il évalue ensuite chaque robot final sur 100 dispositions à 60 s et 180 s (`results\K_eval`, tableau
`summary.md` par `tools\summarize_eval.py`) et trace les comparaisons (`results\K_*.png`).

## Évaluation finale (`run_task67.bat`) -> `results/final/`

Robot final : `results/serie_M/M_D_cam_t180_mixtop` (mélange des 5 meilleures graines). Configuration finale :
`serie_M/M_D_cam_t180.json` (10 graines). Aucune évolution, seulement des évaluations (~30-45 min).

- Jeu de TEST jamais utilisé avant : dispositions 1000000-1000099 (évolution : graines 1-11 par génération,
  validation : 900000-900019, analyse : 700000-700099).
- `test/` : robot final à 60 s, 180 s, 8 seaux + les 10 graines ; boîtes à moustaches et tableau (Task 6).
- `fitness_curves.png` : meilleure et moyenne fitness par génération, 10 graines (Task 6).
- `scenarios/` : 3 scénarios de réussite + cas d'échec, choisis par des règles fixes (médiane), trajectoires,
  `scenarios.md` avec la commande de rejeu dans l'app (Task 7).
- `lesions/` : caméra / mémoire / retour des roues coupés (dispositions d'analyse).
- `robustness/` : arènes modifiées de `robustesse/` (bonus).
- `network.png`, `compute_budget.md` (Task 5).
