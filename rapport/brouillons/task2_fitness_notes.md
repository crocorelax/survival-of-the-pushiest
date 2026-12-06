# Task 2 : notes de travail sur la fonction de fitness

> Notes préparées avec une IA (Claude) pour comprendre les options et décider.
> Les choix sont à faire par l'équipe ; la version « rapport » viendra ensuite,
> comme pour la Task 1. À déclarer dans la section sur l'usage de l'IA.

## 1. Ce que demande la consigne

- La fitness **sous forme de formule**, et **chaque terme expliqué**.
- **Objectif principal : le nombre de seaux sortis.** Se demander s'il faut des
  termes d'aide (« shaping ») : progression des seaux vers l'ouverture la plus
  proche, temps pour finir, pénalités pour les chocs ou pour le robot qui sort.
- **L'aléatoire de l'environnement :** sur combien d'épisodes on évalue chaque
  génotype, et comment on les combine (moyenne, minimum, médiane).
- **Normaliser par le nombre de seaux N**, pour comparer des épisodes à 3 et à 7 seaux.
- **Au moins deux « tricheries »** possibles (le robot maximise la fitness sans
  faire la tâche), et comment la formule les empêche. Exemples de la consigne :
  tourner sur place, longer les murs sans jamais toucher un seau, récompenser
  la distance parcourue.

Et un conseil de la consigne : *« Expect early generations to push almost
nothing out; shaping terms in the fitness function are usually necessary. »*

## 2. L'idée de base : qu'est-ce qu'une fitness ?

C'est **le seul message** que l'évolution reçoit. L'algorithme ne « comprend »
pas la tâche : il garde les génotypes qui ont la meilleure note. Donc :

- l'évolution optimise **exactement** ce que mesure la formule, pas ce qu'on
  voulait dire. Si une faille existe, elle sera trouvée ;
- une fitness qui vaut 0 pour presque tout le monde ne donne **aucune
  direction** : tous les individus se valent, et la sélection devient du
  hasard. C'est le problème du **bootstrap** (démarrage) : au début, aucun
  robot aléatoire ne sort de seau.

Tout le travail de la Task 2 consiste à trouver le compromis entre ces deux
dangers : assez de « miettes » pour démarrer, sans créer de faille.

## 3. Ce que le simulateur fournit déjà

`sim.info()` à la fin d'un épisode :

| Champ | Contenu |
|---|---|
| `n_buckets`, `buckets_out` | nombre de seaux, nombre de seaux sortis |
| `bucket_out_times` | instant de sortie de chaque seau (NaN s'il est resté dedans) |
| `terminated_by` | `"all_out"`, `"robot_left"` ou `"time_limit"` |
| `robot_inside` | le robot est-il encore dans l'arène |
| `wall_hits` | nombre de chocs contre un mur (une longue glissade compte 1) |
| `steps_touching_wall` | nombre de pas passés au contact d'un mur |
| `bucket_contacts` | nombre de fois où le robot a touché un seau |
| `distance_travelled` | distance parcourue par le robot |

Accessibles aussi : `sim.buckets` (positions), `sim.active` (seau encore
dedans ou non), `sim.arena().gaps` et `gap_centre()` (centres des ouvertures).
De quoi calculer la distance de chaque seau à l'ouverture la plus proche, au
début et à la fin de l'épisode.

## 4. Les termes possibles, un par un

Notations pour un épisode : $N$ seaux, $T$ = 60 s, seau $i$ sorti à
l'instant $t_i$, $d_i^0$ et $d_i^{fin}$ = distance du seau $i$ à l'ouverture la
plus proche au début et à la fin.

### 4.1 Terme principal : les seaux sortis (obligatoire)

$$f_{seaux} = \frac{\text{seaux sortis}}{N} \in [0, 1]$$

Divisé par $N$ : c'est la normalisation demandée. 2 seaux sur 3 vaut plus que
3 seaux sur 7.

### 4.2 Bonus de rapidité (optionnel)

Récompenser un seau sorti tôt :
$$f_{temps} = \frac{1}{N}\sum_{i \text{ sortis}} \left(1 - \frac{t_i}{T}\right) \in [0, 1]$$

- **Pour :** départage deux robots qui sortent le même nombre de seaux, et la
  consigne demande de mesurer le « time to completion ».
- **Poids à garder sous 1 :** un seau sorti tard doit toujours valoir plus que
  « pas de seau ». C'est le cas tant que le bonus s'ajoute à $f_{seaux}$.
- **Contre :** un terme de plus à justifier ; utile surtout quand les robots
  sortent déjà des seaux.

### 4.3 Shaping : progression des seaux vers une ouverture (presque indispensable au début)

$$f_{prog} = \frac{1}{N}\sum_{i \text{ restés dedans}} \max\!\left(0,\ \frac{d_i^0 - d_i^{fin}}{d_i^0}\right) \in [0, 1)$$

Un seau rapproché de son ouverture rapporte un peu, même s'il n'est pas sorti.
Un seau sorti compte déjà dans $f_{seaux}$, donc on ne le recompte pas ici.

- **Pour :** donne une direction dès les premières générations (pousser un seau
  « dans le bon sens »).
- **Danger :** si ce terme pèse trop, le robot peut se contenter d'amener les
  seaux **près** des ouvertures sans les sortir. D'où la règle de poids plus bas.
- **Mesuré à la fin seulement** (distance finale moins initiale) : pousser un
  seau en avant puis en arrière ne rapporte rien.

Variante encore plus « bas niveau » pour le tout début : récompenser le robot
qui **s'approche d'un seau** ou **le touche** (`bucket_contacts`). À utiliser
avec prudence : toucher un seau n'est pas le but.

### 4.4 Pénalité : le robot sort de l'arène

La consigne : *« The robot itself must stay inside. »* Dans le simulateur,
l'épisode s'arrête si le robot sort (`terminated_by == "robot_left"`).
Options :
- **fitness de l'épisode à 0** (ou négative) : très clair, le robot apprend vite
  à ne pas sortir ;
- **pénalité fixe** retirée au score.

### 4.5 Pénalité : les chocs contre les murs (optionnel)

$$f_{murs} = \frac{\text{steps\_touching\_wall}}{\text{nombre de pas}} \in [0, 1]$$

- **Pour :** un robot réel qui frotte les murs s'abîme ; pousse vers un
  comportement plus propre.
- **Contre :** pousser un seau le long d'un mur jusqu'à une ouverture peut être
  une **bonne** stratégie. Trop pénaliser les murs l'interdirait. Petit poids.

### 4.6 Ce qu'on ne récompense surtout PAS

- **La distance parcourue** : le robot apprendrait à rouler vite en rond.
- **Le simple fait de bouger / tourner** : tourner sur place serait récompensé.

## 5. Une formule de départ possible

Dans l'esprit de la Task 1 (partir simple, compliquer si nécessaire) :

$$f_{\text{épisode}} =
\begin{cases}
f_{sortie} & \text{si le robot est sorti de l'arène (la pire note, voir le piège ci-dessous)} \\
f_{seaux} + w_t\, f_{temps} + w_p\, f_{prog} - w_m\, f_{murs} & \text{sinon}
\end{cases}$$

**Règle pour les poids :** le shaping ne doit jamais valoir plus qu'un seau
sorti. Comme $f_{prog} < 1$ et qu'un seau sorti vaut $1/N$, prendre
$w_p$ assez petit garantit qu'**un seau sorti rapporte toujours plus que tous
les seaux rapprochés réunis**. Exemple de départ : $w_p = 0{,}1$ (avec au plus
7 seaux, $0{,}1 < 1/7 \approx 0{,}14$), $w_t = 0{,}2$, $w_m = 0{,}05$.
Ce sont des valeurs de départ, à ajuster en regardant les robots.

**Piège à éviter avec la sortie du robot :** à cause de la pénalité murs, un
épisode peut avoir une note **négative** (aucun seau, beaucoup de frottements).
Dans ce cas, sortir de l'arène (note 0) deviendrait **plus intéressant** que
rester dedans : on aurait créé une tricherie. Il faut donc que la sortie soit
toujours la pire note possible, par exemple **−1** au lieu de 0, ou bien
empêcher les autres notes de descendre sous 0.

Option : **diminuer $w_p$ au fil des générations** (beaucoup d'aide au début,
plus du tout à la fin). Plus complexe à justifier, à garder pour plus tard.

## 6. Plusieurs épisodes par génotype

Un seul épisode ne veut rien dire : un génotype peut avoir de la chance (un
seau posé juste devant une ouverture). Chaque génotype est donc évalué sur
**K dispositions**, et on combine les K notes.

**Combien d'épisodes K ?** Plus K est grand, plus la note est fiable, mais plus
c'est cher (K fois plus de simulations). Courant : K = 3 à 10. Avec le
simulateur C++ en Release (environ 0,01 s par épisode), K = 5 reste très
abordable.

**Quelles dispositions ?** Deux grandes options :
- **mêmes K dispositions pour tous les individus d'une génération, renouvelées à
  chaque génération** : comparaison équitable entre individus d'une même
  génération, et le robot ne peut pas « apprendre par cœur » des dispositions
  fixes. Inconvénient : la note d'un individu change d'une génération à
  l'autre ;
- **K dispositions fixes pour toute l'évolution** : notes stables et
  comparables, mais risque de sur-apprentissage (un robot très bon sur ces K
  là, mauvais ailleurs). Le jeu de test final (Task 6) montrerait le problème.

**Comment combiner ?**
- **moyenne** : la plus courante, récompense la performance moyenne ;
- **minimum** : récompense la robustesse (il faut être bon partout), mais très
  sévère et bruitée ;
- **médiane** : ignore une disposition très chanceuse ou très malchanceuse.

Le bruit des capteurs et des moteurs vient en plus : chaque épisode a son
propre bruit (graine `noise_seed`), ce qui pousse aussi vers des robots robustes.

## 7. Les tricheries à discuter (au moins deux sont demandées)

| Tricherie | Pourquoi elle échoue avec la formule de départ |
|---|---|
| Tourner sur place | aucun terme ne récompense le mouvement, aucun seau n'avance : fitness ≈ 0 |
| Longer les murs sans toucher de seau | idem, et la pénalité murs la rend même négative |
| Rouler vite partout | la distance parcourue n'est pas récompensée |
| Amener les seaux près des ouvertures sans les sortir | $w_p$ petit : un seau sorti vaut toujours plus |
| Pousser un seau en avant puis en arrière | la progression est mesurée entre le début et la fin seulement |
| Sortir de l'arène (par exemple en suivant un seau) | note de l'épisode = la pire possible (voir le piège de la section 5) |
| Avoir de la chance sur une disposition facile | K épisodes, moyenne (ou minimum) |

Il faudra **regarder les robots évolués** dans l'appli pour découvrir les
tricheries qu'on n'a pas prévues : la consigne insiste (*« fitness curves
alone hide exploits »*).

## 8. Le lien avec le « staged approach »

La consigne conseille de commencer par **un seul seau posé devant une
ouverture**, puis un seul seau au hasard, puis le cas complet. La même formule
marche à toutes les étapes (avec $N = 1$ au début). Le shaping compte surtout
dans les premières étapes.

## 9. Décisions à prendre

- [ ] Quels termes garder : seaux sortis (oui), temps ?, progression ?, murs ?
- [ ] Que faire si le robot sort : fitness 0, ou pénalité ?
- [ ] Les poids de départ ($w_t$, $w_p$, $w_m$), et la règle « le shaping ne
      dépasse jamais un seau sorti »
- [ ] K, le nombre d'épisodes par génotype
- [ ] Dispositions renouvelées à chaque génération, ou fixes ?
- [ ] Moyenne, minimum ou médiane ?
- [ ] Quelles tricheries présenter dans le rapport (au moins deux)
