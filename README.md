# EcoSim

EcoSim est une simulation d'écosystème cellulaire en **C++23**. Une grille de prairies, d'eau et d'obstacles porte la végétation ; des cerfs, des lapins, des loups et des renards s'y déplacent **librement**, dans toutes les directions. Plusieurs animaux peuvent se trouver sur la même case, et ils se poussent quand leurs corps se touchent. La simulation évolue par générations et son moteur fonctionne indépendamment de l'affichage.

L'application affiche la carte en direct, en **2D** ou dans une **première version 3D**, et permet de consulter l'évolution des statistiques sur des graphiques.

## Démarrage rapide sous Windows

Prérequis : **CMake 3.29 ou plus**, **Ninja** et un compilateur capable de construire les modules C++23 et `import std`. La configuration utilisée pour ce projet est **Clang 22 avec libc++ (llvm-mingw)**. Lancez les commandes suivantes depuis la racine du dépôt :

```powershell
cmake -S . -B cmake-build-debug -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=Debug -DECOSIM_BUILD_TESTS=ON
cmake --build cmake-build-debug --parallel
.\cmake-build-debug\EcoSim.exe
```

Le premier lancement de CMake avec les tests activés récupère **Catch2** depuis GitHub et nécessite donc une connexion Internet. Pour compiler sans les tests, remplacez `-DECOSIM_BUILD_TESTS=ON` par `-DECOSIM_BUILD_TESTS=OFF`.

Si `cmake-build-debug` est déjà configuré, la commande `cmake --build cmake-build-debug --parallel` suffit pour reconstruire l'application dans **le même répertoire**.

L'application fonctionne sous Windows. Elle utilise Win32/GDI pour l'affichage, **Direct3D 11** pour remplir les polygones de la vue 3D et **Direct2D** pour dessiner les animaux de la vue 2D avec la carte graphique ; sans carte graphique utilisable, tout est dessiné avec GDI. La compilation et les tests ont été vérifiés avec ce rendu.

## Réglages de l'accueil

Avant de démarrer, cliquez sur une case et tapez la nouvelle valeur : le premier chiffre remplace l'ancienne. **Entrée** ou un clic ailleurs valide, **Tab** valide et passe à la case suivante, **Échap** annule la saisie. Une valeur hors limites est ramenée à la limite la plus proche ; une case laissée vide garde l'ancienne valeur. Les limites de la case active sont affichées en bas de l'écran. **Valeurs par défaut** réinitialise tous les réglages. Les réglages sont conservés au retour au menu et avec **Recommencer**, mais pas après la fermeture de l'application.

### Préréglages

Les boutons situés sous les colonnes remplacent tous les réglages. Chaque valeur reste modifiable ensuite, et le bouton choisi n'est plus surligné dès qu'une valeur change. **Valeurs par défaut** revient aux réglages d'origine.

| Préréglage | Ce qui change par rapport aux valeurs par défaut | Comportement observé (carte 42 × 26) |
| --- | --- | --- |
| **Équilibre** | Repousse de la végétation 2, fuite des cerfs 50 % et des lapins 75 %, ni meute ni flair | Les quatre espèces sont encore présentes à 400 générations dans **83,2 %** des cas (400 cartes, de 82 à 85 % selon la série de 100). À 1000 générations, elles ne sont plus toutes là que dans 35 % des cas (200 cartes) |
| **Famine** | Aucune repousse, un seul loup et un seul renard | Sur 100 cartes, plus aucun cerf ni lapin à 250 générations. La moitié des extinctions a lieu avant la génération 92 environ pour les lapins et 142 pour les cerfs, qui dépensent peu d'énergie. La faim cause 89 % des morts chez les cerfs et 79 % chez les lapins |
| **Invasion** | Beaucoup plus de loups au départ (une case sur onze), aucune fuite, meute 3 | Sur 100 cartes, la moitié des extinctions a lieu avant la génération 10 environ pour les cerfs comme pour les lapins, par capture. À la génération 100, il ne reste ni cerf ni lapin dans aucune des 100 simulations |

Ces résultats sont des tendances : la carte et les animaux restent tirés au hasard. Les cartes mesurées n'ont pas servi à choisir les valeurs des espèces.

**Les limites de l'Équilibre.** Les espèces qui manquent le plus souvent sont les renards : sur les 400 cartes ci-dessus, ils sont encore là à 400 générations dans 90 % des cas, les cerfs dans 94 %, les loups dans 95 % et les lapins dans 100 %. Sur 100 autres cartes, les quatre espèces sont là à 400 générations dans 78 % des cas sans [génétique](#génétique) et dans 90 % sans [soif](#soif). Au-delà de 400 générations, l'équilibre se défait peu à peu : à 1000 générations, sur 200 cartes, il reste des cerfs sur 98, des lapins sur 199, des loups sur 166 et des renards sur 145.

**Les préréglages dépendent de la taille.** « Équilibre » a été réglé pour une carte d'environ 42 × 26 :

| Taille | Les quatre espèces à 400 générations | Plus aucun cerf ni lapin |
| --- | --- | --- |
| 10 × 10 | 0 % (200 cartes) | 85 % |
| 20 × 14 | 11,5 % (200 cartes) | 1,5 % |
| 30 × 20 | 51 % (200 cartes) | 0 % |
| 42 × 26 | 83,2 % (400 cartes) | 0 % |
| 48 × 27 | 91,5 % (200 cartes) | 0 % |
| 80 × 45 | 100 % (40 cartes) | 0 % |

« Famine » et « Invasion » gardent leur effet aux tailles mesurées (10 × 10, 20 × 14, 48 × 27 et 80 × 45) : à la fin de l'observation (250 générations pour « Famine », 100 pour « Invasion »), il ne reste ni cerf ni lapin dans aucune des 40 simulations de chaque taille. Au-delà de 80 × 45, aucun préréglage n'a été mesuré.

| Colonne | Réglages |
| --- | --- |
| Terrain | Bouton [Île](#une-île) (activée au départ), part d'eau (0 à 50 %) et d'obstacles (0 à 40 %), comptées sur la terre quand la carte est une île, [relief](#relief) (0 à 8 paliers, 8 au départ), repousse de la végétation par génération (0 à 20), [soif](#soif) et [génétique](#génétique) (1 pour activer, 0 pour couper), largeur et hauteur (10 au minimum, voir [Taille de la carte](#taille-de-la-carte)). Les boutons [Saisons](#saisons), [Biomes](#biomes) et [Workers](#workers) sont à part |
| Cerfs et lapins | Nombre au départ (0 à 999 999), chance de naissance (0 à 100 %), chance de fuir (0 à 100 %) |
| Loups | Nombre au départ (0 à 999 999), chance de naissance (0 à 100 %), esprit de meute (0 à 4) |
| Renards | Nombre au départ (0 à 999 999), chance de naissance (0 à 100 %), flair (0 à 4) |

Chaque espèce n'a que **trois réglages**. Ses autres caractéristiques sont fixes (voir [Les quatre espèces](#les-quatre-espèces)) : ce sont elles qui la définissent. Tous les animaux placés au départ ont 50 d'énergie. Les nouveau-nés en ont 30 (voir [Reproduction](#reproduction)). Le nombre d'animaux au départ dépend par défaut de la taille de l'écran. Les bornes sont définies dans `src/ui/presentation/settings_form.cpp` et, pour ce qui dépend de l'espèce, dans `src/ui/presentation/species_style.cpp`.

## Utilisation

| Action | Commande |
| --- | --- |
| Lancer une simulation depuis l'accueil | Bouton **Démarrer** |
| Vitesse x1, x2, x5 ou x10 | Touches `1`, `2`, `3` ou `4` |
| Passer à la vitesse suivante | **Tab** (x1, x2, x5, x10, puis retour à x1) |
| Mettre en pause ou reprendre | **Espace**, ou bouton **Pause** / **Reprendre** sur la carte et les courbes |
| Avancer d'une génération | Flèche **droite** ou **haut**, ou bouton **Génération +1**, pendant la pause |
| Voir le détail d'une case | Clic sur la case ; second clic ou bouton **X** pour fermer |
| [Ajouter des animaux](#ajouter-des-animaux) | Bouton **+ Cerf**, **+ Lapin**, **+ Loup** ou **+ Renard**, puis clic sur une prairie |
| Lancer un [pouvoir divin](#pouvoirs-divins) | Menu **Pouvoirs divins**, choisir **Foudre**, **Incendie**, **Pluie**, **Manne**, **Peste**, **Tornade** ou **Source**, puis clic sur la carte |
| Zoomer sur la carte 2D | **Molette**, vers l'endroit sous la souris |
| Déplacer la carte 2D zoomée | Maintenir le **clic droit** et glisser |
| Revoir toute la carte | Bouton **Recentrer** |
| Afficher l'évolution des populations | Bouton **Courbes**, en haut à droite de la carte |
| Revenir à la carte | Bouton **Retour**, sur l'écran des courbes |
| Redémarrer avec une nouvelle carte et de nouveaux animaux | Bouton **Recommencer**, sur la carte et les courbes |
| Revenir à l'accueil, quitter ou annuler | `Échap` pendant la simulation, puis choisir **Menu**, **Quitter** ou **Annuler** |
| Quitter depuis l'accueil | `Échap` |

L'application s'ouvre sur l'accueil ; aucune simulation ne démarre avant le clic sur **Démarrer**. La simulation continue pendant la consultation du graphique tant qu'elle n'est pas en pause. Pendant la pause, **Génération +1** fait avancer le monde et les courbes d'une seule génération. Sur la carte, chaque animal suit son trajet réel pendant la durée d'une génération, tourné dans le sens de sa marche. La pause fige le mouvement, et un pas manuel est animé en un quart de seconde. La case choisie est encadrée. Son panneau indique le terrain, la végétation et les animaux présents (espèce, sexe, numéro, âge, énergie et, quand la soif est active, eau ; sept au maximum, les autres étant comptés. Avec la génétique, chaque animal a une seconde ligne pour ses gènes, et quatre au maximum sont listés). Il se met à jour à chaque génération et se place du côté opposé à la case. La sélection est conservée en passant par les courbes et effacée par **Recommencer** ou le retour au menu. Un animal est compté sur la case où il se trouvera à la fin du trajet affiché. L'écran **Courbes** présente chaque statistique dans son propre graphique, avec sa propre échelle : effectifs, naissances, morts de faim, morts de soif, morts de vieillesse, cerfs et lapins mangés, énergie moyenne et végétation des prairies. Les cases du haut affichent ou masquent chaque graphique ; les cases **Cerfs**, **Lapins**, **Loups** et **Renards** filtrent les courbes par espèce, et le bouton **Événements** passe du total depuis le début aux valeurs de chaque génération. La légende de chaque graphique donne la valeur actuelle ; en survolant un graphique, elle donne les valeurs de la génération pointée sur tous les graphiques. Le bouton **Gènes** remplace ces graphiques par l'évolution des [gènes](#génétique) ; **Populations** y revient. Les choix sont conservés après **Recommencer** et le retour au menu. La courbe jaune représente les cerfs, la blanche les lapins, la rouge les loups, la violette les renards et la verte la végétation. Sur un graphique étroit, la légende n'affiche que les valeurs, repérées par la couleur. La courbe d'énergie s'arrête quand une espèce n'a plus d'animaux. Un animal à la fois épuisé et trop âgé est compté comme mort de faim.

La touche `Échap` fige la simulation et affiche un choix : **Menu** revient à l'accueil, **Quitter** ferme l'application, **Annuler** reprend l'affichage. Un second appui sur `Échap` annule aussi le choix. Sur la carte, quand une espèce à ajouter ou un pouvoir est choisi, `Échap` le repose d'abord ; si le menu des pouvoirs est déroulé, il le referme avant tout.

Quand il ne reste plus aucun animal, la simulation s'arrête à la dernière génération. La carte et les courbes restent accessibles pour consulter le résultat final.

Le bouton **Recommencer** repart à la génération 0, réinitialise la vitesse à x1 et affiche la nouvelle carte.

### Ajouter des animaux

Sur la carte, en 2D comme en 3D, quatre boutons placent des animaux pendant la simulation.

1. Cliquez sur le bouton d'une espèce : il reste surligné et l'aide en haut de l'écran le rappelle.
2. Chaque clic sur une prairie y place **un** animal, au centre de la case. L'eau et les obstacles sont ignorés.
3. Recliquez sur le même bouton, ou appuyez sur `Échap`, pour terminer. Un autre bouton change d'espèce, et le menu prend un [pouvoir](#pouvoirs-divins) : un seul outil est choisi à la fois.

- **Quel animal :** il est comme ceux du départ : âge 0 (il est donc jeune pendant 5 générations), 50 d'énergie, 100 d'eau et les réglages de son espèce choisis à l'accueil. Le sexe alterne d'un animal placé au suivant dans chaque espèce : deux ajouts donnent une femelle et un mâle.
- **Quand :** pendant la marche ou la pause. Le temps n'avance pas pour autant. Pendant un long calcul, l'animal apparaît une fois la série en cours terminée.
- **Après la fin :** on peut ajouter des animaux à une simulation qui n'en a plus : elle reprend.
- **Courbes :** les effectifs en tiennent compte, mais un animal ajouté n'est pas compté comme une naissance.
- **Panneau :** choisir une espèce ferme le panneau d'une case. Pour consulter une case, terminez d'abord l'ajout.

Le déroulement n'est alors plus celui que la graine seule aurait donné.

### Pouvoirs divins

Sur la carte, en 2D comme en 3D, le menu déroulant **Pouvoirs divins**, à gauche des boutons d'ajout, propose sept actions sur le monde.

1. Cliquez sur le bouton du menu, puis sur un pouvoir : la liste se referme, et le bouton, surligné, porte le nom du pouvoir tenu.
2. **Cliquez sur la carte**, autant de fois que voulu. Toute case peut être visée, eau et obstacles compris, mais seul le sol des prairies change.
3. Appuyez sur `Échap`, ou choisissez de nouveau le même pouvoir dans le menu, pour terminer.

Un clic à côté du menu déroulé le referme sans agir sur la carte ; les autres boutons agissent tout de suite.

| Pouvoir | Zone autour de la case visée | Effet |
| --- | --- | --- |
| **Foudre** | 1,5 case (un carré de 3 × 3) | les animaux atteints meurent ; l'herbe est grillée et laisse des cendres |
| **Incendie** | un carré de 3 × 3 | les cases s'allument, les animaux qui s'y trouvent meurent, puis le feu se propage seul |
| **Pluie** | 3 cases | herbe à 100, feu éteint, cendres effacées ; les animaux atteints retrouvent toute leur eau |
| **Manne** | 3 cases | les animaux atteints retrouvent toute leur énergie et finissent leur repos : adultes et à deux, ils peuvent se reproduire aussitôt |
| **Peste** | 2 cases | les animaux atteints tombent [malades](#la-peste), puis la maladie passe d'un animal à l'autre |
| **Tornade** | 2,5 cases | l'herbe est arrachée ; les animaux atteints sont emportés et déposés sur une prairie au hasard, à plus de 5 cases de la case visée, sans mourir |
| **Source** | la case visée et ses 4 voisines | les prairies deviennent de l'**eau**, à la même hauteur ; les animaux qui s'y trouvaient rejoignent la prairie la plus proche |

**Le feu**

- Une case brûle **2 générations**, puis reste en **cendres 12 générations**. Son herbe est perdue ; elle repousse sur les cendres, mais le feu n'y reprend pas pendant ce temps.
- À chacune de ses deux générations, une case en feu essaie d'allumer ses **quatre voisines**. Une voisine doit porter au moins **5 d'herbe** et ne pas être en cendres. La chance dépend de son [biome](#biomes) : prairie 45 %, forêt 70 %, désert 15 %, marais 0 % (le feu ne s'y propage pas, mais un incendie lancé dessus le brûle). Sans biomes, toutes les prairies valent 45 %.
- L'eau, les obstacles, les cendres et l'herbe broutée à ras l'arrêtent.
- Un animal qui **finit sa marche sur une case en feu** meurt. Les animaux ne fuient pas le feu.
- Le feu a son propre hasard : il ne décale pas celui du reste de la simulation.

#### La peste

- Un animal atteint est malade pendant **5 générations**. Son pelage verdit, le panneau de sa case le dit « malade » et le haut de l'écran compte les malades.
- À chaque génération, après la marche, chaque malade a **8 %** de chances de contaminer chaque animal sain qui se trouve à **1 case** au plus, quelle que soit son espèce.
- À la fin de sa maladie, il a **50 %** de chances de **mourir** ; sinon il guérit et reste **immunisé**. Les petits naissent sains, sans immunité.
- La maladie ne change rien d'autre : un malade marche, mange et peut avoir des petits.
- La peste a son propre hasard : il ne décale pas celui du reste de la simulation.

**Ampleur observée** (24 cartes de 42 × 26 avec « Équilibre », une peste lancée à la génération 60 là où elle atteint le plus d'animaux, suivie 80 générations) :

| | Valeur médiane | De la plus faible à la plus forte |
| --- | --- | --- |
| Animaux infectés au lancer | 128 | 97 à 186 |
| Animaux tombés malades en tout, en part de la population du lancer | 50 % | 28 à 75 % |
| Durée de l'épidémie, en générations | 58 | de 43 à 80 ou plus |

Un peu plus de la moitié des malades disparaissent (55 % au milieu). Aucune espèce ne s'est éteinte, avec ou sans la peste : la population se reconstitue, et 80 générations plus tard elle est même souvent plus nombreuse que dans la même partie sans peste (129 % au milieu, de 83 à 162 %). Ces cartes portent beaucoup d'animaux (environ 2 200 au lancer) ; quand ils sont dispersés, la maladie se transmet mal.

#### La source

- Les cases changées restent de l'eau jusqu'à la fin de la partie. L'eau et les obstacles déjà là ne bougent pas ; l'herbe, le biome et le feu de ces cases disparaissent.
- Les [chemins vers l'eau](#soif) sont recalculés aussitôt : les animaux assoiffés peuvent boire sur les nouvelles berges.
- Un animal ne meurt noyé que s'il ne reste **aucune** prairie sur la carte.
- Une source peut couper un passage : les animaux se retrouvent alors séparés par l'eau.

**À savoir**

- **Quand :** pendant la marche ou la pause. Le pouvoir agit au moment où son [animation](#animations) touche le sol (de 0,1 à 0,9 s après le clic), entre deux générations ; le temps n'avance pas. Le feu, lui, ne se propage qu'avec les générations.
- **Courbes :** les effectifs et la végétation en tiennent compte, mais un animal tué par un pouvoir (foudre, feu, peste, noyade) n'est compté dans aucune cause de mort.
- **À l'écran :** les cendres assombrissent le sol et noircissent les arbres. Le panneau d'une case précise « en feu » ou « brûlé ».
- Seule la **source** change un terrain ; aucun pouvoir ne change le relief. Sans eux, la simulation se déroule exactement comme avant leur ajout.

#### Animations

En 2D comme en 3D, chaque pouvoir est animé en temps réel, pause comprise. La confirmation de sortie (`Échap`) fige les animations : aucun pouvoir n'agit derrière elle. Il n'y a pas de son.

| Animation | Ce qu'on voit | Durée | Le pouvoir agit à |
| --- | --- | --- | --- |
| **Foudre** | un éclair descend du ciel, un éclat bref blanchit la carte, puis une onde et des étincelles | 0,9 s | 0,12 s |
| **Incendie** | un météore tombe en biais et explose : boule de feu, onde, étincelles et fumée | 1,4 s | 0,4 s |
| **Pluie** | un nuage se rassemble, son ombre couvre la zone, les gouttes tombent et font des ronds | 2,4 s | 0,7 s |
| **Manne** | une lumière dorée descend, des grains tombent en se balançant et des étoiles scintillent | 2,2 s | 0,9 s |
| **Peste** | un miasme vert et violet se répand au sol, des bulles montent | 2,2 s | 0,6 s |
| **Tornade** | un entonnoir se forme et serpente, des vents et des débris tournent autour, la poussière se soulève | 2,6 s | 0,9 s |
| **Source** | le sol bouillonne, un jet jaillit, retombe en gouttes et fait des ronds | 2,0 s | 0,5 s |

Les cases en feu portent en plus des **flammes qui dansent**, avec des lueurs, des étincelles et de la fumée ; une case en cendres sur quatre fume encore. Les voiles qui éclairent toute la carte (foudre, explosion) n'ont lieu qu'une fois par lancer, sans clignotement, et ne s'additionnent pas. **Recommencer** avant l'impact annule le pouvoir.

Les animations sont dessinées avec Direct2D (transparence et bords lissés), par-dessus la carte : en 3D, une flamme située derrière un rocher reste visible devant lui. Au-delà de 250 cases en feu, les étincelles et la fumée sont omises ; au-delà de 500, les flammes sont réparties sur une partie des cases, les autres gardant leur sol orange. Mesures en `Release`, image de 1920 × 1080, cases en feu réparties sur toute l'image (cas le plus coûteux), sur un ordinateur de développement : environ 5 ms par image pour 50 cases en feu, 12 ms pour 250 et 16 ms pour 6000.

**Étendue observée d'un incendie** (8 cartes de 42 × 26 avec « Équilibre », un incendie à la génération 60 sur une prairie assez herbue, suivi 80 générations) :

| | Sans biomes | Avec biomes |
| --- | --- | --- |
| Part des prairies brûlées (de la plus faible à la plus forte) | 1 à 6 % | 1 à 3 % |
| Valeur médiane | 1 % | 2 % |
| Durée du feu, en générations | de 1 à 12 | de 1 à 14 |

Les incendies restent petits : sur ces îles, les animaux sont nombreux (plus de 2 000 à la génération 60), et l'herbe qu'ils ont broutée sert de coupe-feu. Huit cartes ne donnent qu'un ordre de grandeur.

## Taille de la carte

La largeur (X) et la hauteur (Y) se saisissent à l'accueil, dans la colonne **Terrain**. Le minimum est de **10 × 10**. Aucun plafond de taille n'est imposé : la saisie accepte jusqu'à 999 999 par côté, bien au-delà de ce qu'un ordinateur peut calculer. La taille proposée au départ est celle qui remplit l'écran avec des cases de 40 pixels.

- **Populations :** quand la taille change, les nombres d'animaux au départ sont recalculés pour garder la même densité (un cerf et un lapin pour 15 cases, un loup pour 150, un renard pour 109, avec un minimum). Les autres réglages sont conservés. Un préréglage encore intact reste actif, recalculé pour la nouvelle taille.
- **Grande carte :** à partir de 20 000 cases, l'accueil prévient que la simulation et la 3D risquent d'être lentes.
- **Mémoire insuffisante :** si la réservation de mémoire échoue, l'application reste sur l'accueil avec un message. Une taille très grande mais réservable peut aussi rendre l'ordinateur très lent avant tout message.
- **Lenteur :** la simulation est calculée dans son propre thread : la fenêtre continue de répondre pendant une génération longue. Quand le calcul ne suit pas la vitesse demandée, les générations en retard sont abandonnées et la simulation ralentit. Le dessin, lui, est lancé par le thread principal, qui se fait aider par ses propres workers pour construire la scène (voir [plus bas](#construction-de-la-scène-sur-plusieurs-threads)) : une grande carte en 3D peut tout de même rendre la fenêtre saccadée. Revenir au menu, recommencer ou quitter attend la fin de la génération en cours.
- **Mémoire :** l'écran reçoit des copies de la simulation. Une grande carte occupe donc plus de mémoire que la simulation seule.

### Réactivité

> Les deux tableaux qui suivent datent d'avant la soif, la génétique, les [workers](#workers) et le dernier réglage des espèces.

Mesures en version `Release`, **sans le dessin**, à partir du démarrage et pendant 6 secondes :

| Carte et vitesse demandée | Générations calculées par seconde | Plus longue image | Retour au menu |
| --- | --- | --- | --- |
| 48 × 27, x10 | 9,8 | 0,2 ms | 1 ms |
| 100 × 100, x10 | 9,8 | 0,1 ms | 1 ms |
| 200 × 200, x10 | 5,2 | 0,03 ms | 125 ms |
| 500 × 500, x1 | 0,8 | 0,01 ms | 5 ms |

Le retour au menu dépend de l'avancement de la génération en cours au moment du clic.

La première génération arrive après le temps d'une génération à la vitesse choisie, d'où un peu moins que la vitesse demandée sur une durée courte.

### Vitesse mesurée

Mesures sur un ordinateur de développement, en version **optimisée** (`Release`). En version `Debug`, utilisée par défaut dans CLion, tout est nettement plus lent. Les populations sont celles proposées au départ.

| Carte | Animaux (pic sur 40 générations) | Une génération (moyenne) | Image 2D entière | Image 3D |
| --- | --- | --- | --- | --- |
| 48 × 27 | 1 000 | 5 ms | 6 ms | 14 ms |
| 100 × 100 | 9 000 | 50 ms | 23 ms | 79 ms |
| 200 × 200 | 34 000 | 210 ms | 91 ms | 290 ms |
| 500 × 500 | 214 000 | 2,1 s | 100 ms | 1,7 s |
| 1000 × 1000 | non mesuré | non mesuré | 280 ms | non mesurée |

Les images sont mesurées avec la population de départ, avant que les animaux se multiplient : elles sont ensuite plus lentes. Elles ont été mesurées avant l'ajout des collisions, qui n'ajoute pas de dessin.

Elles datent aussi d'avant le relief. Comparé à une carte plate, de 42 × 26 à 200 × 120, un relief de 3 ou 4 paliers a allongé une image 3D de 5 à 20 % et une image 2D de 20 à 35 % (mesures en version `Debug`, utiles pour la comparaison seulement).

### Dessin 3D par la carte graphique

La 3D est construite par le processeur : la caméra projette chaque point, puis les polygones sont rangés du plus loin au plus proche (algorithme du peintre). Le **remplissage** de ces polygones, qui coûtait le plus, est confié à la carte graphique avec **Direct3D 11** : elle remplit les mêmes polygones, dans le même ordre, sans tampon de profondeur, puis l'image est copiée dans celle de la fenêtre, où GDI dessine les textes, les boutons et les courbes. Les polygones non convexes, comme une touffe d'herbe, sont d'abord découpés en triangles. Si Direct3D n'est pas utilisable (pas de carte graphique, ou erreur en cours de route), la 3D est dessinée avec GDI comme avant.

Mesures en version `Release`, en 1920 × 1080, **hors écran** (la copie vers la fenêtre n'est pas comptée), après 20 générations avec les réglages par défaut. Chaque méthode est mesurée seule, par bloc de 15 images, puis on prend la médiane de 3 exécutions. **Elles datent d'avant le calcul de la scène sur plusieurs threads : un seul thread construit la scène** (voir la partie suivante pour la version actuelle) :

| Carte | Polygones | Animaux | 3D avec GDI | 3D avec Direct3D, processeur graphique intégré | 3D avec Direct3D, carte NVIDIA |
| --- | --- | --- | --- | --- | --- |
| 24 × 14 | 2 555 | 106 | 3,4 ms | 2,5 ms (×1,3) | 1,5 ms (×2,3) |
| 48 × 27 | 9 651 | 391 | 12,5 ms | 4,4 ms (×2,9) | 3,2 ms (×3,9) |
| 100 × 100 | 74 661 | 3 114 | 89,2 ms | 21,3 ms (×4,2) | 24,2 ms (×3,7) |
| 150 × 150 | 161 129 | 6 422 | 284,1 ms | 48 ms (×5,9) | 66,5 ms (×4,3) |
| 200 × 200 | 291 465 | 11 867 | 514 ms | 80,9 ms (×6,4) | 81,3 ms (×6,3) |
| 300 × 300 | 655 004 | 26 735 | 1 223,6 ms | 210,8 ms (×5,8) | 187 ms (×6,5) |

![Durée d'une image 3D avec GDI et avec Direct3D](docs/images/perf_3d.svg)

![Durée d'une image 3D : GDI, Direct3D sur le processeur graphique intégré et sur la carte dédiée](docs/images/perf_3d_comparaison.svg)

- **Ce qui reste au processeur :** la construction de la scène (projection, tri et découpe) représente 33 % de l'image à 48 × 27 et 81 % à 300 × 300. Sur les grandes cartes, la carte graphique ne coûte plus que 5 à 10 %. Les points sont projetés sur le processeur avec une caméra figée une fois par image (`CameraFrame`) : recalculer ses axes à chaque point coûtait environ 40 % de la construction de la scène. Projeter aussi les points sur la carte graphique ne supprimerait qu'une partie de ce qui reste : la création des objets, leur tri et le calcul des coins des blocs resteraient sur le processeur.
- **Une image presque identique :** les polygones sont les mêmes, mais les deux méthodes ne remplissent pas exactement les mêmes pixels au bord d'un polygone. Sur la même scène, environ 2 % des pixels diffèrent à 48 × 27 et 5 % à 100 × 100, surtout autour des touffes d'herbe, un peu plus fines avec Direct3D. Ni l'une ni l'autre ne lisse les bords.
- **Démarrage :** à la première image en 3D, la création de Direct3D et des deux petits programmes de la carte graphique prend environ 86 ms, puis la première image environ 18 ms.
- **Quelle carte graphique :** par défaut, Direct3D utilise celle que Windows choisit, ici le **processeur graphique intégré Intel**. `GpuChoice::Discrete` choisit celle qui a le plus de mémoire vidéo, ici la **NVIDIA GeForce RTX 5070 Ti Laptop**. Les deux sont proches : la carte dédiée est plus rapide à 24 × 14, 48 × 27, 300 × 300, plus lente à 100 × 100, 150 × 150 et équivalente ailleurs (à 10 % près). D'une exécution à l'autre, la carte dédiée varie davantage, de 19 à 30 ms à 100 × 100 par exemple. Une première mesure, qui alternait les méthodes à chaque image, désavantageait nettement la carte dédiée ; je suppose que son horloge ralentit entre deux de ses images, mais je ne l'ai pas vérifié. Les mesures sont donc faites par blocs, une méthode à la fois, comme un affichage continu. L'application garde le choix de Windows. Le dessin logiciel de Direct3D (WARP) n'est jamais utilisé : il serait plus lent que GDI.
- **Tests :** le découpage en triangles (`Triangulate`) est en C++ pur et testé. Le dessin par la carte graphique est dans `src/render`, et n'est pas testé automatiquement.

![Répartition du temps d'une image 3D avec Direct3D](docs/images/perf_3d_repartition.svg)

### Construction de la scène sur plusieurs threads

La construction de la scène par le processeur, qui restait la plus grosse part de l'image, est maintenant **partagée entre les threads**. Le thread principal se fait aider par un groupe de workers **à lui**, à part de celui de la simulation (un seul thread à la fois peut lancer un travail sur un groupe), créé à la première image de la carte. Il a le même nombre de workers : le nombre de cœurs moins deux, soit 22 ici.

**Ce qui est réparti,** par paquets d'au moins 64 éléments, comme pour la simulation :

- le **tri des cases** du plus loin au plus proche, quand il y a du relief : les morceaux sont triés à part puis fusionnés deux à deux (`StableSortInPackets`), ce qui donne exactement le résultat de `std::stable_sort` ;
- la **création des objets** : le modèle de chaque animal, les touffes d'herbe et les rochers de chaque case ;
- la **projection des polygones** : chaque paquet de cases remplit sa propre liste ;
- la **réunion** de ces listes dans la liste finale ;
- côté carte graphique, le **découpage en triangles** et l'**écriture des sommets**, par blocs de 16 384 polygones : la place de chaque polygone dans la mémoire de la carte graphique est calculée d'avance, et deux threads n'écrivent jamais au même endroit ;
- en 2D, les **formes des animaux**, à partir de 8 192 animaux : en dessous, le calcul est plus court que le réveil des workers.

**Ce qui reste sur un seul thread :** quelques petits calculs de places (compter les objets de chaque groupe), le dessin lui-même (la carte graphique en 3D, Direct2D en 2D, GDI pour les textes), la lecture de l'image et sa copie dans la fenêtre.

**Le même résultat :** la scène est identique, polygone pour polygone, à celle d'un seul thread. C'est vérifié de trois façons : des tests (`tests/ui/parallel_scene_test.cpp`) sur des cartes avec et sans relief, avec 0, 3 et 7 workers ; une empreinte de 64 scènes 3D et 2D comparée à celle de l'ancien code, qui est identique ; et l'image de la carte graphique, identique pixel pour pixel avec et sans workers sur les six tailles mesurées.

**Les tampons sont gardés** d'une image à l'autre (`SceneBuilder`). Sur une grande carte, une scène occupe plusieurs dizaines de mégaoctets : les réserver à Windows puis les lui rendre à chaque image coûtait presque autant que la construire (mesuré à 300 × 300 avec des workers mais sans garder les tampons : réunir les listes et libérer les tableaux pesaient 31,6 ms sur 53,5 ms). Après la première image, plus aucune mémoire n'est réservée tant que la carte ne grandit pas. Le rattachement des nouveau-nés à leur parent (`AttachNewbornsToParents`) ne construit plus une table de toute la population, mais seulement celle des parents recherchés.

Mesures dans les mêmes conditions que la 3D plus haut, avec le processeur graphique intégré ; chaque variante est mesurée seule, médiane de 3 blocs de 15 images, puis moyenne de 2 exécutions complètes :

| Carte | Animaux | Image 3D, un seul thread | Image 3D, workers et tampons gardés | Gain | Construction de la scène, avant puis après |
| --- | --- | --- | --- | --- | --- |
| 24 × 14 | 106 | 2,1 ms | 1,8 ms | ×1,2 | 0,2 ms puis 0,2 ms |
| 48 × 27 | 391 | 4,2 ms | 2,6 ms | ×1,6 | 1,5 ms puis 0,8 ms |
| 100 × 100 | 3 114 | 19,4 ms | 6,5 ms | ×3 | 13,5 ms puis 2 ms |
| 150 × 150 | 6 422 | 42,4 ms | 11,1 ms | ×3,8 | 27,4 ms puis 3,1 ms |
| 200 × 200 | 11 867 | 75,8 ms | 17,8 ms | ×4,3 | 52,3 ms puis 5,2 ms |
| 300 × 300 | 26 735 | 163,5 ms | 38,5 ms | ×4,2 | 130,2 ms puis 11,7 ms |

![Durée d'une image 3D avec Direct3D : un seul thread, puis les workers](docs/images/perf_3d_parallele.svg)

![Construction de la scène 3D selon le nombre de workers](docs/images/perf_3d_workers.svg)

- **Un gain croissant :** de ×1,2 sur la plus petite carte à ×4,3 à 300 × 300, où l'image passe de 163,5 à 38,5 ms. La construction de la scène seule passe de 130,2 à 11,7 ms.
- **Le gain cesse de croître vers 7 à 11 workers :** à 300 × 300, la construction avec tampons neufs passe de 117 ms (aucun worker) à 46,5 ms avec 7 et 41,3 ms avec 22 ; à 100 × 100, de 11,3 à 5 puis 4,5 ms. Le reste (tri, calcul des places, mémoire) ne se partage pas, ou peu.
- **Avec la simulation en route :** les workers du dessin et ceux de la simulation se partagent les mêmes cœurs. Mesuré pendant qu'une autre partie de la même taille tourne en continu, le gain reste du même ordre : 100 × 100 : 20,7 ms puis 7,4 ms (×2,8); 200 × 200 : 75,7 ms puis 21,9 ms (×3,5); 300 × 300 : 182,1 ms puis 49 ms (×3,7) (une seule exécution).
- **La 2D n'y gagne presque rien :** son image coûte 13,4 ms à 300 × 300 et est faite surtout par Direct2D, qui dessine sur un seul thread ; le calcul des formes ne pesait que 0,8 ms.
- **Pas vérifié :** l'effet des workers du dessin sur la vitesse de la simulation, un ordinateur avec moins de cœurs, et la version `Debug`.

### Durée d'une génération

Mesures dans les mêmes conditions (médiane de 25 générations après 20 générations d'échauffement, puis de 3 exécutions), sur un processeur de 24 threads : 22 workers et le thread de calcul.

| Carte | Animaux | Sans workers | Avec workers | Gain |
| --- | --- | --- | --- | --- |
| 24 × 14 | 290 | 2,5 ms | 1,8 ms | ×1,4 |
| 48 × 27 | 956 | 10 ms | 3,9 ms | ×2,6 |
| 100 × 100 | 8 242 | 76,8 ms | 19,7 ms | ×3,9 |
| 150 × 150 | 14 483 | 160,3 ms | 34,4 ms | ×4,7 |
| 200 × 200 | 28 704 | 332,4 ms | 67,8 ms | ×4,9 |
| 300 × 300 | 64 689 | 959,3 ms | 176,7 ms | ×5,4 |

![Durée d'une génération sans et avec les workers](docs/images/perf_generation.svg)

L'écartement des corps un petit pas sur trois (voir les [collisions](#collisions)) ramène le calcul d'une génération de 11,8 à 9,9 ms sur 10 cartes de 42 × 26 avec « Équilibre ».

### Dessin 2D par la carte graphique

En 2D, le **fond** reste dessiné et gardé par GDI (voir plus bas). Ce sont les **animaux** qui passent par la carte graphique, avec **Direct2D**. Leur forme est calculée en C++ pur (`BuildFlatShapes`) : une liste de disques, de traits aux bouts ronds et de petits carrés, déjà placés en pixels. GDI les rejoue comme avant, ou Direct2D les dessine. Le fond est gardé dans la mémoire de la carte graphique, et relu seulement quand une case a changé de couleur : la carte graphique le recopie, Direct2D dessine les animaux par-dessus, puis l'image est copiée dans celle de la fenêtre. Le cadre de la case choisie, les textes et les boutons sont dessinés ensuite par GDI. Sans carte graphique utilisable, tout est dessiné avec GDI.

Mesures dans les mêmes conditions que la 3D, avec une case choisie, **fond inchangé** :

| Carte | Animaux | 2D avec GDI | 2D avec Direct2D, processeur graphique intégré | 2D avec Direct2D, carte NVIDIA |
| --- | --- | --- | --- | --- |
| 24 × 14 | 106 | 1,4 ms | 3,1 ms (×0,4) | 1,9 ms (×0,7) |
| 48 × 27 | 391 | 4 ms | 4,4 ms (×0,9) | 2,8 ms (×1,4) |
| 100 × 100 | 3 114 | 5 ms | 5,3 ms (×0,9) | 4 ms (×1,2) |
| 150 × 150 | 6 422 | 8,4 ms | 5,6 ms (×1,5) | 4 ms (×2,1) |
| 200 × 200 | 11 867 | 14,4 ms | 8,1 ms (×1,8) | 9,4 ms (×1,5) |
| 300 × 300 | 26 735 | 33,8 ms | 16,3 ms (×2,1) | 19,9 ms (×1,7) |

![Durée d'une image 2D : GDI, Direct2D sur le processeur graphique intégré et sur la carte dédiée](docs/images/perf_2d_comparaison.svg)

- **Un gain surtout sur les grandes cartes :** le processeur graphique intégré n'est plus rapide que GDI qu'à partir de 150 × 150. Sur les petites cartes, GDI est aussi rapide, voire plus (1,4 contre 3,1 ms à 24 × 14), car la carte graphique recopie et relit une image entière à chaque image, ce qui coûte à elle seule environ 2,5 ms avec le processeur graphique intégré.
- **Le fond changé :** relire le fond après un changement de couleur coûte environ 4,2 ms de plus, sur l'image concernée seulement : le fond change au plus une fois par génération.
- **La carte dédiée :** la carte NVIDIA est plus rapide que le processeur graphique intégré à 24 × 14, 48 × 27, 100 × 100, 150 × 150, plus lente à 200 × 200, 300 × 300 et équivalente ailleurs (à 10 % près). L'application garde le choix de Windows, comme en 3D.
- **Lissage :** Direct2D adoucit les bords des disques et des traits, que GDI laisse en escalier. Environ 1,3 % des pixels diffèrent de GDI à 48 × 27, et aucun à 300 × 300 où les animaux ne sont plus que des carrés de deux pixels. Sans lissage, l'écart tomberait à 0,6 %, et le dessin irait un peu plus vite (de l'ordre de 0,5 à 1 ms).
- **GDI inchangé :** le dessin des animaux par GDI donne exactement les mêmes pixels qu'avant ce changement (0 pixel de différence sur trois cartes comparées).
- **Une première version, en triangles Direct3D,** était plus rapide à 300 × 300 (environ 11 ms au lieu de 16 ms avec le processeur graphique intégré) : Direct2D a un coût par forme plus élevé. Il a été préféré pour sa simplicité : les disques et les traits sont des formes toutes faites.

### Fond de la carte 2D

En 2D, le **fond** (sol, quadrillage et ombres du relief) est **gardé d'une image à l'autre**, et les animaux sont dessinés par-dessus. Sans changement, il est seulement recopié. Quand l'herbe change, **seules les cases dont la couleur a changé sont repeintes**. Il est redessiné en entier après un zoom, un déplacement ou un changement de carte, et à chaque changement quand les cases font moins de 4 pixels. Les rectangles sont aussi remplis avec un seul pinceau Windows réutilisé. La mémoire et le pinceau donnent la même image qu'avant, au pixel près (40 images comparées à l'ancien dessin) ; les paliers de couleur, ajoutés ensuite, changent légèrement les teintes.

Mesures en version `Release`, en 1920 × 1080, **hors écran** (la copie vers la fenêtre n'est pas comptée), à la 5ᵉ génération, trois séries en alternance avec l'ancienne version. La dernière colonne a été mesurée quand le fond était encore redessiné en entier. Les populations et les temps de cette partie datent d'avant le dernier réglage des espèces :

| Carte | Animaux | Fond inchangé : avant | après | Fond à redessiner : avant | après |
| --- | --- | --- | --- | --- | --- |
| 48 × 27 | 170 | 6 à 7 ms | **2 à 3 ms** | 6 à 7 ms | 5 à 6 ms |
| 100 × 100 | 1 300 | 29 à 30 ms | **3 à 4 ms** | 30 à 31 ms | **23 à 24 ms** |
| 200 × 200 | 5 200 | 109 à 110 ms | **7 à 8 ms** | 107 à 112 ms | **83 à 85 ms** |
| 600 × 600 | 46 600 | 114 à 122 ms | **66 à 87 ms** | 127 à 132 ms | 99 à 126 ms |

- **Fond inchangé :** les images affichées entre deux générations, pendant la pause comprise. C'est là que le gain est grand.
- **Fond à redessiner :** la première image après un zoom ou un déplacement, et, avec des cases de moins de 4 pixels, après chaque changement.
- La vue **3D** n'est pas concernée.

**Repeindre seulement les cases modifiées** compte surtout en x10, où une nouvelle génération arrive très souvent. Sur 30 générations successives, **48 à 74 % des cases visibles changent d'herbe** à chaque fois : le travail évité reste donc limité. Première image de chaque génération, animaux compris, valeur du milieu de trois séries en alternance (générations 5 à 35, puis 80 à 110) :

| Carte | Fond redessiné en entier | Cases modifiées seulement |
| --- | --- | --- |
| 100 × 100 | 30 à 40 ms | 25 à 26 ms |
| 200 × 200 | 114 à 126 ms | 77 à 91 ms |
| 200 × 200, zoomée | 34 à 42 ms | 25 à 30 ms |
| 600 × 600 (cases de moins de 4 pixels) | environ 216 à 340 ms | pas de changement |

Les temps varient beaucoup d'une série à l'autre : ces chiffres donnent un ordre de grandeur. Les images comparées pendant ces générations à un fond entièrement redessiné étaient identiques.

**Paliers de couleur.** En 2D, la couleur d'une prairie montre la quantité d'herbe **arrondie à la dizaine** : de 0 à 100, cela fait **11 teintes**. Une case n'est ainsi repeinte que lorsqu'elle change de teinte. La simulation garde la quantité exacte, tout comme le panneau d'une case ; la vue 3D n'a pas changé. À l'œil, la différence est très faible. Sur les mêmes générations, la part des cases à repeindre passe de **48 à 74 %** à **5 à 11 %**. Valeur du milieu de trois séries en alternance :

| Carte | Une teinte par point d'herbe | Par paliers |
| --- | --- | --- |
| 48 × 27 | 8 à 10 ms | 6 à 8 ms |
| 100 × 100 | 24 à 27 ms | **10 à 15 ms** |
| 200 × 200 | 85 à 89 ms | **28 à 36 ms** |
| 200 × 200, zoomée | 25 à 30 ms | **13 à 19 ms** |

Le nombre de paliers est `GrassShades`, dans `src/ui/presentation/species_style.ixx`.

### Workers

Le calcul peut être réparti entre plusieurs threads, les **workers**. Le bouton **Workers**, en haut à droite de l'accueil, les active (au départ) ou les coupe.

- **Même partie :** avec ou sans workers, une même graine donne **exactement la même simulation** ; seule la vitesse change.
- **Paquets adaptés :** les animaux sont confiés par paquets dont la taille suit leur nombre. On vise environ **4 paquets par thread**, sans descendre sous **64 animaux**. Un thread qui a fini prend le paquet suivant : celui qui tombe sur une foule en prend moins que les autres. Jusqu'à 64 animaux dans un groupe, le thread de calcul travaille seul.
- **Seulement les utiles :** à chaque travail, il n'y a de réveillé qu'un worker de moins que de paquets, le thread de calcul prenant sa part. Les autres dorment. Le calcul n'attend pas un worker réveillé trop tard, quand tout est déjà pris.
- **Combien :** au plus le nombre de cœurs de l'ordinateur moins deux (au moins un), plus le thread de calcul. Ces workers sont créés une seule fois, quand une simulation dépasse 64 animaux, puis gardés.
- **À l'écran :** en haut de la carte, « threads sollicités : X sur Y » donne le plus grand nombre sollicité à la fois pendant la dernière génération. Il **suit la population**. Y est le nombre disponible, thread de calcul compris.
- **Ce qui est réparti :** les **décisions** (fuir, boire, chercher, chasser), les **déplacements** et le calcul des poussées des **collisions**. Les repas, les captures, les couples et les naissances restent sur un seul thread. Le dessin a son propre groupe de workers, à part de celui-ci (voir [Construction de la scène sur plusieurs threads](#construction-de-la-scène-sur-plusieurs-threads)).

| Animaux traités ensemble, avec 23 threads | Taille d'un paquet | Threads sollicités au plus |
| --- | --- | --- |
| 60 | un seul paquet | 1 |
| 400 | 64 | 7 |
| 3 000 | 64 | 23 |
| 12 000 | 131 | 23 |

#### Le test intégré

Sur l'accueil, en haut à gauche, **Comparer les workers** joue la même carte deux fois à la vitesse **x10** : d'abord **avec** les workers, puis **sans**, quel que soit le bouton Workers. Le bouton du dessous choisit la durée de chaque partie : **50, 100 (au départ), 200, 500 ou 1000 générations**. Les réglages et la taille de carte sont ceux de l'accueil.

- **Pendant le test :** la carte s'affiche, avec la partie et la génération en cours. **Courbes du test** montre le bilan qui se remplit en direct ; **Carte** revient à la carte. La pause, la vitesse, les ajouts d'animaux et les pouvoirs divins sont **verrouillés**, car ils fausseraient la comparaison. `Échap` suspend le test et propose de le quitter ; la génération déjà commencée se termine.
- **À la fin :** le bilan s'affiche. **Relancer le test** tire une nouvelle carte ; **Menu** revient à l'accueil.

La **latence** est le temps de calcul d'une génération. Ni la copie envoyée à l'écran ni le dessin ne sont comptés. Le bilan donne :

| Élément | Contenu |
| --- | --- |
| Conclusion | Combien de fois les workers sont plus rapides ou plus lents. Sous 5 % d'écart, les deux sont dits à peu près égaux. |
| Tableau | Temps de calcul total, latence moyenne, médiane, seuil sous lequel tiennent 95 % des générations, plus rapide, plus lente, générations de plus de 100 ms (le x10 n'est alors plus tenu) et threads sollicités au plus. |
| Courbe de latence | Une courbe avec et une sans, génération par génération. Un trait rouge marque 100 ms quand l'axe l'atteint. |
| Temps cumulé | La somme des temps de calcul depuis le début. |
| Animaux | Leur nombre, qui explique en grande partie la latence. |
| Parties identiques | Le bilan vérifie que les deux parties ont eu les mêmes populations et finissent avec les mêmes animaux. |

Au survol d'une courbe, les valeurs de la génération visée s'affichent. Si tous les animaux meurent, les deux parties s'arrêtent plus tôt. La première génération avec workers comprend leur création. Un test dure au moins 5 secondes par partie pour 50 générations, et plus quand le calcul ne suit pas le x10. Un seul essai ne suffit pas pour conclure sur un petit écart : les temps varient d'un moment à l'autre.

#### L'historique des tests

Le bilan de chaque test **fini** est gardé. Le bouton **Historique des tests (N)**, sous le choix de la durée, ouvre la liste des tests, du plus récent au plus ancien : date, taille de la carte, nombre de générations, temps de calcul avec puis sans workers, conclusion en quelques mots et état des parties (identiques ou différentes). Un clic sur une ligne rouvre **le même écran de bilan qu'à la fin du test**, avec son tableau et ses courbes. **Retour** ou `Échap` revient à la liste, puis à l'accueil ; la molette fait défiler la liste.

- **Fichier :** `%APPDATA%\EcoSim\benchmarks.txt`, créé au besoin. Sans variable `APPDATA`, c'est `benchmarks.txt` dans le dossier courant. C'est du texte : une section par test, avec la taille de la carte, la durée, les mesures de chaque génération et le nombre d'animaux. Il est lu au lancement, et réécrit à chaque fin de test : le nouveau fichier est écrit à côté puis remplace l'ancien, donc une coupure ne laisse pas un fichier à moitié écrit.
- **Combien :** les **30 derniers** tests. Au-delà, le plus ancien est oublié.
- **Quand :** dès la fin du test, avant même de quitter l'écran du bilan. Un test **quitté avant la fin** n'est pas gardé : seule la comparaison complète a un sens.
- **Ce qui est gardé :** la taille de la carte, la durée, les mesures et le résultat de la comparaison des parties. Les autres réglages de la partie (populations, eau, relief…) ne le sont pas : un bilan rouvert ne les montre pas.
- **En cas de problème :** un fichier absent ou abîmé n'empêche jamais de démarrer (les bilans complets lus avant l'erreur sont gardés). Si l'écriture échoue, l'accueil le signale avec sa cause (dossier impossible à créer, fichier impossible à écrire ou à remplacer) et les bilans restent dans la liste jusqu'à la fermeture. `BenchmarkHistory::Save` renvoie un `std::expected<void, HistoryError>` : rien en cas de succès, la cause sinon.

#### Comparer à la main

1. Démarrez une simulation, laissez-la avancer et notez, en haut de la carte, la **moyenne** du temps de calcul et le nombre de générations.
2. Revenez au menu (`Échap`, puis **Menu**), cliquez sur **Workers**, puis sur **Démarrer**. Quand seul ce réglage a changé, **la même carte est reprise**. **Recommencer**, lui, tire toujours une nouvelle carte.
3. Comparez la moyenne **à la même génération**.

Le temps affiché ne compte que le calcul des générations : ni la copie envoyée à l'écran, ni le dessin. Ajouter des animaux à la main change la partie.

**Mesures** en version `Release`, sur un ordinateur à 24 cœurs logiques (22 workers), réglages de départ, sur les mêmes graines. Les fourchettes réunissent des séries faites à des moments différents : les temps changent beaucoup d'un moment à l'autre, même sans modifier le programme. Les deux dernières colonnes donnent le gain par rapport à un seul thread. La dernière est la version précédente, où les déplacements restaient sur un seul thread, mesurée à chaque fois en alternance avec l'actuelle. Les parties comparées étaient identiques avec et sans workers. Ces mesures datent d'avant le dernier réglage des espèces : les populations ne sont plus tout à fait les mêmes.

| Carte | Animaux en moyenne | Avec les workers, par génération | Gain | Gain sans les déplacements répartis |
| --- | --- | --- | --- | --- |
| 48 × 27 | 400 | 1,5 à 2,6 ms | **× 1,7 à 1,9** | × 1,6 à 1,8 |
| 64 × 40 | 900 | 3,0 à 4,8 ms | **× 2,2 à 2,5** | × 1,9 à 2,2 |
| 100 × 100 | 3 000 | 11 à 15 ms | **× 2,1 à 3,0** | × 1,8 à 2,4 |
| 200 × 200 | 12 800 | 34 à 57 ms | **× 3,2 à 4,1** | × 2,3 à 2,9 |
| 500 × 500 (12 générations) | 40 800 | 113 à 163 ms | **× 3,5 à 5,3** | × 2,3 à 3,3 |

Répartir les déplacements apporte d'autant plus que les animaux sont nombreux : sur la plus grande carte, une génération prend environ un tiers de temps en moins.

**La taille minimale** a été choisie en essayant 32, 64, 100 et 200, quand les déplacements n'étaient pas encore répartis : 32 et 200 donnaient de moins bons gains sur les cartes jusqu'à 100 × 100 ; 64 faisait au moins aussi bien que 100 sur les petites et se valait avec lui sur les grandes. Les deux réglages sont dans `src/simulation/workers/workers.ixx` (`MinAnimalsPerPacket`, `PacketsPerThread`) ; le meilleur choix peut changer d'un ordinateur à l'autre. Les temps varient d'une mesure à l'autre, et en version `Debug` ils sont bien plus longs.

Le gain reste loin du nombre de cœurs, notamment parce qu'une partie du calcul se fait sur un seul thread.

## Génération de la carte

La carte est construite par **bruit de valeur** : des valeurs sont tirées au sort sur une grille espacée, puis lissées entre elles, avec de grandes formes (tous les 8 cases) et des détails (tous les 4). Les cases voisines se ressemblent ainsi.

| Relief | Ce qu'il décide |
| --- | --- |
| **Altitude** | Les cases les plus basses deviennent de l'**eau**, les plus hautes des **obstacles**, selon les parts réglées à l'accueil. |
| **Humidité** | La **végétation de départ** : des régions riches et des régions pauvres. Toutes les quantités de 0 à 100 sont réparties à parts égales. Quand les [biomes](#biomes) sont activés, elle les place aussi. |

**Aucune prairie n'est isolée.** Seule la plus grande zone de prairies reliées par un côté est gardée ; les autres poches deviennent de l'eau (si elles sont basses) ou des obstacles. Si la plus grande zone réunit moins de 95 % des prairies, d'autres reliefs sont essayés, 20 au maximum, et le moins morcelé est gardé. Les parts finales peuvent donc dépasser un peu les réglages : sur 1000 cartes de 42 × 26, la correction a retiré au plus 3 % de la carte pour les réglages (10 %, 10 %), (25 %, 20 %) et (30 %, 0 %), et au plus 6 % pour (50 %, 40 %), où il reste alors très peu de prairie (sans [île](#une-île) : 4 % et 8 %). Un terrain réglé à 0 % n'est jamais ajouté.

La même graine redonne la même carte.

### Une île

La carte est **au départ une île** entourée par la mer, préréglages compris. Le bouton **Île** de l'accueil, sous la colonne **Terrain**, la coupe ou la rétablit ; **Valeurs par défaut** et le choix d'un préréglage la rétablissent.

- **La côte :** la mer occupe tout le bord, puis les cases les plus au large, jusqu'à **28 %** de la carte au moins. La distance au centre est brouillée par l'altitude : la côte a des caps et des baies, différents d'une graine à l'autre. Sur 100 cartes de 42 × 26 (10 % d'eau), la mer occupe de 31 à 37 % de la carte, 35 % au milieu.
- **L'intérieur :** l'altitude baisse vers les bords, ce qui place les montagnes plutôt au centre. Les parts d'**eau** (des lacs) et d'**obstacles** réglées à l'accueil portent sur la terre. Un lac ouvert sur la mer en fait partie : c'est une baie.
- **Pour la simulation :** la mer est de l'eau comme une autre. Les animaux n'y vont pas et [boivent](#soif) depuis les côtes. Il reste moins de terre que sans île, avec le même nombre d'animaux au départ.
- **Même hasard :** avec ou sans île, une graine tire les mêmes reliefs et place la suite du hasard au même endroit ; les terrains, eux, diffèrent.
- **À l'écran :** la mer a le [dessin de toute l'eau](#dessin-de-leau). En 2D, elle continue jusqu'aux bords de la fenêtre ; en 3D, elle se confond avec celle du [décor](#vue-3d). Le panneau d'une case dit **Mer**, et **Eau** pour un lac.

### Dessin de l'eau

La mer, les lacs et l'eau créée par la [Source](#la-source) ont le **même dessin**, avec ou sans île.

- **En 3D :** ni dalle ni quadrillage. Des hauts-fonds de plus en plus clairs et une **écume** qui va et vient longent la terre. L'eau d'une source sur une hauteur reste à sa hauteur, avec les mêmes teintes et la même écume. Les couleurs de l'eau suivent la [saison](#saisons).
- **En 2D :** pas de quadrillage ; l'eau est plus claire le long de la terre et plus foncée au large.
- **Plages :** une terre basse (paliers 0 et 1) au bord de l'eau a du sable ; plus haute, son bord est une falaise en 3D.
- **Case choisie :** une case d'eau est entourée d'un cadre blanc qui laisse voir l'eau.

## Relief

La carte n'est pas plate : chaque case a une **hauteur**, comptée en paliers. Le réglage **Relief** fixe le palier le plus haut, de 0 à 8 (8 au départ).

- **Forme :** les paliers viennent de la même **altitude** que l'eau et les obstacles. L'eau reste au palier 0 et les obstacles se trouvent sur les hauteurs. Jusqu'à 4, la terre est découpée en paliers de surfaces égales.
- **Montagnes :** de 5 à 8, plus un palier est haut, plus il est étroit : les plaines s'élargissent et de vrais sommets se dressent. La **roche** apparaît à partir du palier 5 et la **neige** à partir du palier 7.
- **Mêmes cartes :** le réglage ne change ni les terrains ni l'herbe d'une graine, seulement les hauteurs.
- **Montée :** à moins d'une demi-case devant lui, un palier plus haut **divise par deux la vitesse** d'un animal. À plat et en descente, il garde sa vitesse. Tous les écarts de hauteur se franchissent : aucune falaise ne bloque le passage.
- **Le reste ne change pas :** vision, captures, collisions, reproduction et herbe ignorent la hauteur.
- **En 2D :** jusqu'au palier 4, plus une case est haute, plus elle est claire ; au-delà, elle prend la couleur de la roche puis de la neige, et un rocher porte une pointe enneigée. Une **ombre** longe le pied de chaque marche, du côté bas. Quand les cases mesurent moins de 4 pixels, seule la teinte reste.
- **En 3D :** les cases sont surélevées et leurs flancs visibles ; une hauteur cache ce qui est derrière elle (tournez la caméra pour voir derrière une montagne). Au-dessus du palier 4, chaque marche est **deux fois plus haute**, et les rochers des sommets sont coiffés de neige. Les animaux montent et descendent en douceur.
- **Panneau d'une case :** au-dessus du sol, la ligne du terrain précise le palier.

Avec 0, la carte est plate : la simulation et le dessin sont ceux d'une carte sans relief.

**Survie sur les montagnes** (100 cartes de 42 × 26 avec « Équilibre », suivies 200 générations) : sur des [îles](#une-île), aucune espèce ne s'éteint, avec 3 paliers comme avec 8 ; la population médiane est un peu plus faible avec 8 (environ 1 020 animaux contre 1 090). Sans île, avec 8 paliers, les loups disparaissent sur 4 cartes et les renards sur 9 (2 et 4 avec 3 paliers).

## Vue 2D

Au départ, la carte tient entière à l'écran, centrée, avec des cases carrées aussi grandes que possible. Si ses proportions diffèrent de celles de l'écran, la mer d'une [île](#une-île) continue jusqu'aux bords ; sans île, des bandes sombres apparaissent. La molette zoome jusqu'à des cases de 80 pixels, ou davantage si la vue d'ensemble les montre déjà plus grandes. Quand les cases mesurent moins de 4 pixels, le sol est dessiné pixel par pixel, sans quadrillage, et les animaux les plus petits deviennent des points. Le zoom est conservé avec **Recommencer** tant que la taille ne change pas.

## Déplacements

La grille sert au décor (terrain et végétation) ; les animaux, eux, ont une position libre. La case d'un animal est celle située sous lui.

Une génération est découpée en **10 petits pas**. À chacun, les herbivores **décident tous ensemble** d'une direction et d'une allure, à partir de la même situation, puis agissent l'un après l'autre ; les chasseurs font ensuite de même. Après sa décision, un animal :

- il tourne **progressivement** vers cette direction (0,65 radian au plus par petit pas) ;
- il avance selon sa **vitesse** : 100 correspond à une case par génération à pleine allure ;
- quand il a [soif](#soif), il rejoint l'eau ;
- il ralentit de moitié à l'approche d'un palier plus haut (voir [Relief](#relief)) ;
- en forêt et dans un marais, il avance moins vite (voir [Biomes](#biomes)) ;
- devant l'eau, un obstacle ou le bord, il essaie des directions de plus en plus écartées, et ne passe pas entre deux obstacles qui se touchent par un coin.

| Espèce | Comportement |
| --- | --- |
| **Cerfs et lapins** | Sur une herbe suffisante (30 ou plus pour un cerf, 5 ou plus pour un lapin), ils flânent à petite allure. Sinon, ils cherchent l'herbe la plus riche jusqu'à 2 cases, en préférant ce qui est proche et devant eux, avec un peu d'hésitation. Ils mangent une fois par génération, là où ils se trouvent à la fin. Un cerf ne peut pas brouter les 5 derniers points d'herbe d'une case : ils restent aux lapins. |
| **Loups et renards** | Les loups voient à 2,5 cases, les renards à 1,5. Ils foncent sur la proie la plus proche parmi celles qu'ils mangent : cerfs et lapins pour un loup, lapins seulement pour un renard. Sans proie, ils errent. Une proie à moins de 0,45 case est capturée, au plus une fois par génération ; ils flânent ensuite. |

Le vieillissement, la perte d'énergie, les naissances et la repousse ont toujours lieu une fois par génération. Le trajet de la dernière génération est enregistré : l'affichage le rejoue sans recalculer la simulation. La **vitesse d'une espèce ne coûte pas d'énergie** ; seul l'écart dû au [gène de vitesse](#génétique) en coûte.

### Les quatre espèces

| Caractéristique fixe | Cerf | Lapin | Loup | Renard |
| --- | --- | --- | --- | --- |
| Vitesse (% de case par génération) | 140 | 100 | 80 | 110 |
| Énergie perdue par génération | 1 | 1 | 2 | 2 |
| Âge maximum | 140 | 70 | 200 | 200 |
| Herbe mangée au maximum, ou énergie par proie | 12 | 5 | 25 | 35 |
| Énergie pour se reproduire | 80 | 50 | 80 | 70 |
| Reste brouter sur une herbe d'au moins | 30 | 5 | | |
| Herbe qu'il ne peut pas brouter | 5 | 0 | | |
| Eau perdue par génération (sur 100) | 3 | 2 | 2 | 2 |
| Repas offert au chasseur | 100 % | 50 % | | |
| Distance de vue avant l'instinct (cases) | | | 2,5 | 1,5 |
| Proies | | | cerfs et lapins | lapins |
| Rayon du corps (cases) | 0,18 | 0,12 | 0,20 | 0,16 |

Avec la [génétique](#génétique), la vitesse, la vue, le corps, la réserve et les dépenses d'un individu s'écartent de ces valeurs selon ses gènes.

| Réglage proposé au départ | Cerf | Lapin | Loup | Renard |
| --- | --- | --- | --- | --- |
| Chance de naissance | 30 % | 70 % | 4 % | 8 % |
| Instinct | fuite 25 % | fuite 25 % | meute 2 | flair 1 |

Chaque caractéristique fixe est écrite à un seul endroit, dans la classe de l'espèce (`Deer::Traits`, `Rabbit::Traits`, `Wolf::Traits`, `Fox::Traits`, le seuil d'herbe `GrazingThreshold`, la réserve `Deer::UngrazableVegetation`, la vue `Sight` et le régime `Eats`).

## Soif

En plus de son énergie, chaque animal a de l'**eau**, de 0 à 100. Il en perd à chaque génération, selon son espèce (deux fois plus dans le désert, voir [Biomes](#biomes)) ; **à 0, il meurt de soif**. Un animal placé au départ commence à **100**, un nouveau-né à **50** : il naît donc assoiffé et va d'abord boire. Quand la soif est coupée, il naît à 100.

- **Avoir soif :** à 60 ou moins, il part boire. La **fuite passe avant** ; la soif passe avant la reproduction, la nourriture et la chasse. Un chasseur assoiffé capture tout de même une proie qui se trouve à portée.
- **Pas de petits :** un animal assoiffé **ne se reproduit pas** : il ne cherche pas de partenaire et ne peut pas être choisi. La soif est jugée au moment où le couple se forme, comme l'âge et l'énergie.
- **Boire :** il suffit de passer sur une **berge**, une prairie qui touche l'eau par un côté. La jauge revient aussitôt à 100.
- **Trouver l'eau :** à la création de la simulation, le chemin vers la berge la plus proche est calculé depuis chaque prairie (`WaterRoutes`). Un animal assoiffé le suit : il connaît son territoire, même sans voir l'eau, et contourne les obstacles. Ce calcul n'est refait que lorsqu'une [source](#la-source) change le terrain.
- **Sans eau accessible :** la soif reste active. Quand aucune prairie ne touche l'eau (une carte sans [île](#une-île) avec 0 % d'eau ; une île a toujours la mer), personne ne peut boire. Un animal placé au départ meurt au plus tard après 34 générations pour un cerf et 50 pour les autres. Il ne peut se reproduire que tant qu'il n'a pas soif (moins de 14 générations pour un cerf, 20 pour les autres), et ses petits, assoiffés de naissance, ne se reproduisent jamais. Toutes les espèces s'éteignent donc : sur 100 cartes de 42 × 26 sans île ni eau, avec les réglages de départ, il ne restait aucun animal à la génération 50. Pour une carte sans eau où les animaux vivent normalement, réglez la soif à 0.
- **Suivi :** le panneau d'une case donne l'eau de chaque animal, et les courbes comptent les **morts de soif**.

Sur 100 îles de 42 × 26 avec 10 % de lacs, la moitié des prairies sont à 2 pas au plus d'une berge, 90 % à 6 pas au plus et 99 % à 10 pas au plus : la mer n'est jamais loin. Sur une île de 200 × 200, l'intérieur s'en éloigne : 3, 11 et 21 pas. Sans [île](#une-île), les distances sont de 5, 13 et 22 pas, quelle que soit la taille (42 × 26 à 200 × 200).

**Effet observé** (100 cartes de 42 × 26, 400 générations, réglages de départ, génétique coupée) : sur des îles, la soif ne cause presque aucune mort (moins de 0,01 %), mais elle change le déroulement, car les animaux assoiffés quittent leur repas ou leur chasse et se retrouvent au bord de l'eau.

| Espèce encore présente | Sans soif | Avec soif |
| --- | --- | --- |
| Cerfs | 74 | 73 |
| Lapins | 28 | 44 |
| Loups | 74 | 66 |
| Renards | 7 | 6 |

## Saisons

Les saisons sont **coupées** au départ et dans les préréglages. Le bouton **Saisons** de l'accueil, dans l'encadré **Saisons** sous les colonnes des espèces, fait défiler les durées : coupées, 10, 25 ou 50 générations par saison. Une année enchaîne printemps, été, automne et hiver ; la génération 0 est au printemps. **Valeurs par défaut** et le choix d'un préréglage les coupent de nouveau : activez-les après avoir choisi le préréglage.

| Saison | Repousse de l'herbe | Chance de naissance |
| --- | --- | --- |
| Printemps | 200 % | 150 % |
| Été | 130 % | 110 % |
| Automne | 70 % | 90 % |
| Hiver | 0 % | 50 % |

L'encadré rappelle ces effets, que les saisons soient activées ou non.

- **Repousse :** le pourcentage s'applique au réglage « repousse ». L'herbe restant un nombre entier, la quantité d'une saison est répartie entre ses générations. Sur une année, une case reçoit la même herbe que sans saisons, à un point près ; comme elle plafonne à 100, une partie de la repousse du printemps peut toutefois se perdre.
- **Naissances :** le pourcentage multiplie la chance de chaque espèce, sans dépasser 100 %. Les lapins (70 % au départ) sont plafonnés au printemps.
- **À l'écran :** le bandeau nomme la saison, le sol des prairies change de teinte en 2D comme en 3D (vif au printemps, jauni en été, roux en automne, enneigé en hiver) et le fond des [courbes](#utilisation) est découpé par saison. La teinte ne change que le dessin : la quantité d'herbe est celle du panneau d'une case.

Sans saisons, la simulation se déroule exactement comme avant leur ajout.

**Effet observé** (cartes de 42 × 26, graines 1 à 400 pour « Équilibre » et 1 à 200 pour les réglages de départ, 400 générations). La colonne indique la durée d'une saison.

| « Équilibre » | Coupées | 10 | 25 | 50 |
| --- | --- | --- | --- | --- |
| Les quatre espèces présentes | 84,5 % | 68,0 % | 22,8 % | 0 % |
| Cerfs présents | 95,2 % | 96,0 % | 97,5 % | 58,0 % |
| Lapins présents | 100 % | 100 % | 100 % | 68,2 % |
| Loups présents | 95,8 % | 95,0 % | 95,2 % | 14,5 % |
| Renards présents | 89,5 % | 74,0 % | 24,2 % | 0 % |

| Réglages de départ | Coupées | 10 | 25 | 50 |
| --- | --- | --- | --- | --- |
| Les quatre espèces présentes | 7,0 % | 4,0 % | 0,5 % | 0 % |
| Plus aucun cerf ni lapin | 18,5 % | 12,5 % | 18,5 % | 68,5 % |

- **Saisons courtes (10) :** les renards disparaissent plus souvent ; « Équilibre » garde ses quatre espèces dans 68 % des cas au lieu de 84,5 %.
- **Saisons de 25 générations :** les renards ne restent que sur une carte sur quatre.
- **Saisons de 50 générations :** l'hiver sans herbe est trop long, l'écosystème s'effondre : plus aucun renard, et des loups sur moins d'une carte sur six.
- **« Famine » et « Invasion »** gardent leur effet : sur 100 cartes chacune, il ne reste presque jamais de cerf ni de lapin, quelle que soit la durée.

Sans saisons, « Équilibre » donne ici 84,5 % contre 83,2 % dans le tableau des [préréglages](#préréglages), dans la plage de 82 à 85 % qu'il indique : seules les valeurs mesurées sur les mêmes cartes se comparent.

## Biomes

Les biomes sont **coupés** au départ et dans les préréglages. Le bouton **Biomes** de l'accueil, dans l'encadré **Biomes**, les active ou les coupe. Une prairie est alors de la prairie ordinaire, de la forêt, du désert ou un marais ; l'eau et les obstacles ne changent pas. **Valeurs par défaut** et le choix d'un préréglage les coupent de nouveau.

| Biome | Part des prairies | Effets |
| --- | --- | --- |
| Prairie | 45 % | aucun |
| Forêt | 25 % | un chasseur n'y repère une proie qu'à **50 %** de sa distance de vue ; on y marche à **80 %** |
| Désert | 20 % | l'herbe n'y repousse qu'à **25 %** ; la soif y monte **deux fois** plus vite |
| Marais | 10 % | l'herbe y repousse à **200 %** ; on y marche à **50 %** |

- **Placement :** l'[humidité](#génération-de-la-carte) décide, sans tirage au sort de plus : le désert occupe les prairies les plus sèches, le marais les plus humides, la forêt celles qui viennent juste après. Une graine garde ses terrains, ses paliers et son herbe de départ avec ou sans biomes. Comme l'humidité fixe aussi cette herbe, le désert en a peu dès le départ et le marais beaucoup.
- **Repousse :** le pourcentage s'applique au réglage « repousse » et se combine avec la [saison](#saisons). La quantité est répartie en nombres entiers sur les générations : un désert à 25 % gagne un point toutes les quatre générations quand la repousse vaut 1.
- **Forêt :** elle ne cache que les proies, aux chasseurs qui les cherchent. Une proie à portée de capture est prise comme ailleurs, et les herbivores voient les chasseurs comme ailleurs.
- **Marche et soif :** la vitesse est celle du biome où l'animal commence son petit pas ; la perte d'eau, celle du biome où il finit sa génération.
- **Ce qu'ils ne changent pas :** les animaux ne choisissent pas leur biome, et le chemin vers l'eau l'ignore.
- **À l'écran :** chaque biome a sa teinte de sol, qui suit aussi la saison. La forêt porte un sapin et le marais deux flaques en 2D (quand les cases mesurent au moins 8 pixels) ; un arbre et une flaque en 3D. Le panneau d'une case nomme son biome.

Sans biomes, la simulation se déroule exactement comme avant leur ajout.

**Effet observé** (cartes de 42 × 26, graines 1 à 400 pour « Équilibre » et 1 à 200 pour les réglages de départ, 400 générations).

| « Équilibre » | Sans biomes | Avec biomes | Avec biomes, saisons de 10 | Avec biomes, saisons de 25 |
| --- | --- | --- | --- | --- |
| Les quatre espèces présentes | 84,5 % | 44,2 % | 28,5 % | 6,5 % |
| Cerfs présents | 95,2 % | 79,8 % | 99,5 % | 100 % |
| Lapins présents | 100 % | 100 % | 100 % | 100 % |
| Loups présents | 95,8 % | 81,5 % | 84,0 % | 79,2 % |
| Renards présents | 89,5 % | 58,2 % | 35,8 % | 7,2 % |

| Réglages de départ | Sans biomes | Avec biomes |
| --- | --- | --- |
| Les quatre espèces présentes | 7,0 % | 7,5 % |
| Lapins présents | 45,0 % | 79,5 % |
| Loups présents | 62,5 % | 61,5 % |
| Plus aucun cerf ni lapin | 18,5 % | 4,0 % |

- **Les chasseurs y perdent :** avec « Équilibre », les loups et les renards disparaissent plus souvent, et les quatre espèces sont bien moins souvent là. La forêt, qui cache les proies, en est une cause probable ; la part de chaque effet n'a pas été mesurée.
- **Les lapins y gagnent :** avec les réglages de départ, ils survivent bien plus souvent (79,5 % des cartes contre 45 %), et il ne reste ni cerf ni lapin sur 4 % des cartes au lieu de 18,5 %.
- **« Famine » et « Invasion »** gardent leur effet : sur 100 cartes chacune, il ne reste presque jamais de cerf ni de lapin.
- Les préréglages ont été réglés **sans biomes** et n'ont pas été modifiés.

## Reproduction

Il faut **une femelle et un mâle** de la même espèce. Les deux doivent être adultes (5 générations au moins), avoir assez d'énergie pour leur espèce, avoir fini leur repos et ne pas avoir [soif](#soif). Un animal seul ne se reproduit jamais.

1. **Se chercher :** un animal prêt repère à 8 cases un partenaire prêt et encore sans couple, et se dirige vers lui. La fuite d'un herbivore passe avant ; la recherche de nourriture et la chasse viennent après.
2. **Former un couple :** après chaque petit pas, une femelle prête prend le mâle libre le plus proche, à 0,6 case au plus. Un couple vaut pour la génération en cours.
3. **La portée :** à la fin de la génération, si les deux sont encore en vie, la **chance de naissance** réglée à l'accueil décide s'il y a une portée. Les petits apparaissent près de leur mère.
4. **Après :** chaque parent dépense 20 points d'énergie et se repose.

| | Cerf | Lapin | Loup | Renard |
| --- | --- | --- | --- | --- |
| Petits par portée | 1 à 2 | 2 à 5 | 2 | 1 à 3 |
| Repos après une portée (générations) | 8 | 5 | 45 | 10 |

Les animaux placés au départ alternent femelle et mâle, pour que chaque espèce ait les deux. Le sexe d'un nouveau-né est tiré au sort.

## Génétique

Chaque animal a trois **gènes**, en pourcentage de la valeur normale de son espèce, de **70 à 130 %**. Le réglage **Génétique** les active (1, au départ) ou les coupe (0). Coupés, tous les animaux valent 100 % et la simulation se déroule exactement comme sans génétique.

| Gène | Avantage | Ce qu'il change |
| --- | --- | --- |
| **Vitesse** | fuir, chasser et rejoindre l'eau plus vite | la distance parcourue |
| **Vue** | repérer plus loin | la distance à laquelle il voit la nourriture, les proies, les chasseurs et les partenaires |
| **Taille** | plus de réserves | la réserve d'énergie (100 à 100 %), le corps (collisions et dessin), les bouchées d'un herbivore, le repas qu'il offre à un chasseur, et le seuil d'énergie pour se reproduire |

**Le prix.** L'énergie perdue à chaque génération est multipliée par `100 % + (vitesse − 100) + (vue − 100) / 2 + (taille − 100)`. Un animal à 110 % de vitesse perd ainsi 10 % d'énergie de plus ; la vue coûte deux fois moins. Les fractions de point sont cumulées d'une génération à l'autre. Une petite taille coûte moins et abaisse aussi le seuil de reproduction, mais réduit la réserve.

**Transmission**

- **Au départ :** les animaux placés, y compris ceux [ajoutés à la main](#ajouter-des-animaux), ont des gènes tirés entre 90 et 110 %.
- **À la naissance :** pour **chaque gène**, le petit reçoit au hasard la valeur de sa mère ou de son père, puis une mutation de −5 à +5 points. Il n'y a pas de moyenne des deux parents, qui effacerait vite les différences.
- **Mêmes cartes :** les gènes ont leur propre générateur de hasard. Une même graine donne la même carte et les mêmes places de départ, avec ou sans génétique.

**Suivi.** Le panneau d'une case donne les gènes de chaque animal. Sur l'écran **Courbes**, le bouton **Gènes** montre la moyenne de chacun par espèce. Son axe, centré sur 100 %, va de 90 à 110 %, ou plus large (80 à 120, puis 70 à 130) quand les valeurs l'exigent. La courbe s'arrête quand l'espèce disparaît.

### Évolution observée

Sur 100 cartes de 42 × 26, réglages de départ, moyenne des gènes à 400 générations des populations d'au moins 10 animaux. Entre parenthèses, le nombre de ces cartes où la moyenne dépasse 100 % : **sans sélection, ce serait environ la moitié**.

| Espèce (cartes retenues) | Vitesse | Vue | Taille |
| --- | --- | --- | --- |
| Lapins (42) | **106,8 %** (34) | 97,6 % (17) | **89,0 %** (7) |
| Cerfs (70) | **101,7 %** (45) | 100,5 % (37) | **95,9 %** (15) |
| Loups (40) | 101,6 % (23) | **102,3 %** (29) | **98,3 %** (12) |
| Renards (8) | trop peu de cartes | | |

- **Les herbivores évoluent** : ils deviennent plus rapides et plus petits. L'écart grandit avec le temps : chez les lapins, la taille moyenne vaut 98,8 % à 100 générations, 94,1 % à 200 et 89,0 % à 400.
- **Les loups** ont une tendance plus faible : ils voient un peu plus loin et sont un peu plus petits. Les **renards** survivent trop rarement pour conclure.
- **Pourquoi la petite taille ?** Elle coûte moins d'énergie et permet de se reproduire avec moins, ce qui l'avantage probablement ; la part de chaque cause n'a pas été mesurée.
- **Une partie peut s'écarter de la tendance :** sur une seule carte, le hasard compte beaucoup, surtout pour une petite population.
- **Survie :** à 400 générations, la génétique change peu le nombre de cartes où chaque espèce survit (génétique coupée, puis activée : cerfs 73 et 74, lapins 44 et 42, loups 66 et 61, renards 6 et 13).

## Mâles et femelles à l'écran

Le **mâle est plus foncé**, la **femelle plus claire**, et un détail propre à l'espèce les distingue.

| Espèce | Femelle | Mâle |
| --- | --- | --- |
| Cerf | sans bois | **bois** de chaque côté de la tête |
| Lapin | oreilles **roses** | oreilles **bleues** |
| Loup | **museau pâle** | **crinière** sombre |
| Renard | queue unie | queue au **bout blanc** |

### Les jeunes

Avant 5 générations, un animal est **jeune** : il ne peut pas encore se reproduire. Il est dessiné à 65 % de la taille d'un adulte, avec une **grosse tête** et une teinte à part. Les deux sexes se ressemblent à cet âge.

| Jeune | Son détail |
| --- | --- |
| Faon | des **taches blanches** sur le dos |
| Lapereau | de **courtes oreilles** grises |
| Louveteau | deux petites **oreilles rondes** |
| Renardeau | une **queue courte** |

À 5 générations, il prend l'apparence de son sexe. Les animaux placés au départ ont l'âge 0 : ils apparaissent donc jeunes pendant les 5 premières générations. La taille réduite ne concerne que le dessin : **les collisions utilisent le même corps à tout âge**, deux jeunes peuvent donc sembler se pousser sans se toucher. Le panneau d'une case précise « jeune ».

En 2D, les détails sont dessinés à partir d'un corps de 3 pixels de rayon ; plus petit, seules la taille et la teinte restent. La 3D ajoute les mêmes détails aux modèles. Les titres de l'accueil et les courbes gardent une couleur par espèce.

## Collisions

Chaque animal a un **corps rond**, dont le rayon est fixé par son espèce. Ceux qui se superposent sont **écartés** : ce sont des collisions souples. L'écartement n'a lieu qu'**un petit pas sur trois** : sur les dix petits pas d'une génération, il suit les 4e, 7e et 10e. Les animaux s'arrêtent donc toujours écartés.

- Entre deux écartements, les animaux se déplacent librement. Pour qu'ils ne se superposent pas aussitôt, chaque corps compte avec une **zone de contact** de 0,05 case : ils sont écartés jusqu'à laisser 0,1 case entre leurs corps dessinés. Cette zone ne s'applique pas entre un chasseur et les proies qu'il mange, qui doivent pouvoir se toucher.
- Le plus petit corps recule davantage : chacun recule selon la surface de l'autre.
- Toutes les poussées sont calculées avant d'être appliquées. Une poussée est limitée à 0,2 case par écartement.
- Personne n'est poussé dans l'eau, dans un obstacle ou hors de la carte.
- Deux animaux exactement au même point, comme un nouveau-né sur son parent, partent en sens opposés, sans tirage au sort.
- Les captures ont lieu **avant** l'écartement. Les corps d'un chasseur et de sa proie se touchent à moins de 0,45 case : ils ne l'empêchent pas de l'attraper.

Un chevauchement partiel peut subsister dans une foule ou contre un obstacle. Mesures sur 10 simulations de 42 × 26 avec « Équilibre », 100 générations, à la fin d'une génération sur cinq, avec les rayons de base des espèces :

| Écartement | Animaux couverts à plus de moitié par un autre | Animaux qui en touchent un autre | Durée d'une génération |
| --- | --- | --- | --- |
| Aucun | 29 % (mesure plus ancienne) | | |
| À chaque petit pas, sans zone de contact | 5,6 % | 58 % | 11,8 ms |
| Un petit pas sur trois, avec la zone de contact | 8,4 % | 35 % | 9,9 ms |

Écarter moins souvent fait gagner environ 17 % de temps de calcul, au prix de plus de corps très enfoncés (de 5,6 à 8,4 %). La zone de contact évite en revanche que beaucoup d'animaux se touchent juste après un écartement. Les durées sont celles d'un ordinateur de développement en version `Release` : elles servent à comparer les lignes entre elles.

## Fuite et meutes

Chaque espèce a un **instinct**, réglable à l'accueil (dernière ligne de sa colonne) ; **0** le désactive.

| Réglage | Comportement | Valeur de départ |
| --- | --- | --- |
| **Chance de fuir (%)** (cerfs et lapins) | À chaque génération, l'herbivore a cette chance d'être sur ses gardes. Il s'éloigne alors à pleine allure des chasseurs qui le mangent, situés à 2 cases ou moins, surtout du plus proche. | 25 |
| **Esprit de meute (vue +)** (loups) | La valeur s'ajoute à la distance de vue. Près d'un congénère, chacun vise un côté de la proie pour lui couper la route ; sans proie, ils se regroupent. Le repas est partagé à parts égales avec les loups à 1,5 case au plus, sans créer d'énergie. | 2 |
| **Flair (vue +)** (renards) | La valeur s'ajoute à la distance de vue. | 1 |

Les obstacles ne bloquent pas la vue.

## Vue 3D

Sur la carte, le bouton **Vue 3D** change l'affichage sans toucher à la simulation ; **Vue 2D** revient à la carte à plat. Les commandes de temps, les courbes, la confirmation Échap et le panneau d'une case fonctionnent dans les deux vues.

| Action en 3D | Commande |
| --- | --- |
| Tourner autour de la carte et changer l'inclinaison | Maintenir le **clic droit** et glisser |
| Se rapprocher ou s'éloigner | **Molette** |
| Revenir à la vue d'ensemble | Bouton **Recentrer** |
| Voir le détail d'une case | **Clic gauche** sur le sol ou le flanc de la case |

Les obstacles sont des blocs, les cerfs des modèles jaunes, les lapins de petits modèles clairs, les loups des modèles rouges plus hauts et les renards de petits modèles violets (avec des détails selon le [sexe](#mâles-et-femelles-à-lécran)), orientés dans le sens du déplacement. La couleur des prairies suit la végétation. Avec les [biomes](#biomes), une case de forêt porte un arbre à la place des touffes, et une case de marais une flaque. Des touffes d'herbe poussent sur les autres prairies : une case rase (végétation inférieure à 5) n'en a pas, puis leur nombre (jusqu'à cinq) et leur hauteur augmentent avec la végétation. Elles raccourcissent quand un cerf ou un lapin broute et repoussent au fil des générations. Avec la repousse par défaut de 1 par génération, la croissance est progressive ; le réglage **Repousse végétation** l'accélère. La vue choisie est conservée après **Recommencer** et le retour au menu ; la position de la caméra aussi, tant que la taille de la carte ne change pas.

**Décor.** En 3D, la carte est entourée d'une mer à vaguelettes jusqu'à l'horizon. Au loin, un ciel porte un soleil et des **nuages qui dérivent**.

- **Eau de la carte :** la mer et les lacs sont dessinés avec le décor, de la [même façon](#dessin-de-leau).
- **Sur une [île](#une-île) :** la mer de la carte se prolonge dans celle du décor.
- **Sans île :** la carte est posée sur un socle de terre et de roche, entouré de hauts-fonds et d'écume.

- **Saisons :** le ciel, le soleil et la mer en suivent les couleurs ; sans [saisons](#saisons), c'est un beau jour.
- **Horizon :** il reste derrière la carte. La vue de départ n'en montre qu'une bande ; penchez la caméra (clic droit, vers le bas) pour voir plus de ciel. Vue de près ou de dessus, il ne reste que la mer. Le soleil se découvre en tournant.
- **Mouvement :** l'eau et les nuages suivent le temps réel, pause comprise.
- **Sans effet sur la partie :** le décor n'est que du dessin. Il ne lit que la taille de la carte et la place de son eau, pas les animaux, et la simulation ne le connaît pas. La vue 2D n'a ni ciel ni vagues.

Limites de cette première version : la scène est construite par le processeur, et ses polygones sont remplis par la carte graphique avec Direct3D 11 (ou par GDI si elle n'est pas utilisable), sans textures ni éclairage dynamique. En 3D, les modèles d'animaux proches peuvent encore se chevaucher ; le panneau d'une case donne les effectifs réels. La caméra vise toujours le centre de la carte et reste au-dessus des plus hauts sommets, même zoomée et penchée à fond. La sélection vise le dessus ou le flanc d'une case, mais ignore les blocs : cliquer sur le haut d'un obstacle peut choisir la case située derrière. Avec du relief, un animal qui touche le bord d'une marche peut paraître légèrement coupé par elle ou passer devant.

## Règles de la simulation

À chaque génération :

1. Après un [incendie ou la foudre](#pouvoirs-divins), le feu s'étend et les cendres vieillissent.
2. La végétation repousse sur les prairies qui ne brûlent pas, plus ou moins selon la [saison](#saisons) et le [biome](#biomes) quand ils sont activés.
3. Pendant 10 petits pas, les cerfs et les lapins, puis les loups et les renards, se déplacent ; ceux qui passent sur une berge boivent, et les chasseurs capturent les proies qu'ils atteignent (au plus une chacun). Après un petit pas sur trois, les animaux qui se superposent sont écartés.
4. Les cerfs et les lapins encore vivants mangent la végétation de la case où ils se trouvent ; ceux qui finissent sur une case en feu meurent, comme les chasseurs.
5. Pendant une [peste](#la-peste), les malades contaminent leurs voisins ; à la fin de leur maladie, ils meurent ou guérissent.
6. Les survivants vieillissent et perdent de l'énergie, ainsi que de l'eau si la soif est active (deux fois plus dans le désert). Les femelles qui ont trouvé un partenaire pendant la génération peuvent mettre bas, avec une chance ajustée par la saison.
7. Les animaux morts sont retirés ; les effectifs, la végétation totale et les événements de la génération sont enregistrés par `SimulationStats`.

Ce modèle s'écarte du sujet, qui prévoit le choix d'une cellule voisine à chaque génération.

La carte et les populations initiales sont générées au démarrage d'une simulation et à chaque redémarrage. Des graines fixes peuvent être utilisées dans les tests pour reproduire un scénario. La reproduction est exacte **avec le même programme compilé** ; un autre compilateur, ou la version `Debug` au lieu de `Release`, peut arrondir les calculs autrement, et la partie finit alors par s'écarter.

## Organisation du code

Les fichiers `.ixx` exposent les modules C++ ; leurs implémentations sont dans les fichiers `.cpp`.

| Emplacement | Responsabilité |
| --- | --- |
| `src/world/` | Cellules, terrains, biomes et leurs effets, positions et génération du monde. |
| `src/animals/` | Ce qui est commun : classe de base `Animal`, interface `Habitat` et catalogue des espèces. |
| `src/animals/herbivores/` | La famille `Herbivore` et ses espèces, `Deer` et `Rabbit`. |
| `src/animals/predators/` | La famille `Predator` et ses espèces, `Wolf` et `Fox`. |
| `src/simulation/simulation/` | Classe `Simulation` : cycle des générations, déplacements et repousse. |
| `src/simulation/habitat/` | Classe `GridHabitat` : voisinage des animaux, captures et partage des repas. |
| `src/simulation/stats/` | Classe `SimulationStats` : historique et événements. |
| `src/simulation/settings/` | Réglages, valeurs par défaut et préréglages. |
| `src/simulation/season/` | Les saisons : leur succession et leurs effets sur la repousse et les naissances. |
| `src/simulation/powers/` | Les pouvoirs divins : leur effet sur la carte et les animaux, la propagation du feu et de la peste. |
| `src/simulation/clock/` | Classe `SimulationClock` : vitesses et pause. |
| `src/simulation/workers/` | Classe `WorkerPool` : les threads qui se partagent les paquets d'animaux, de taille adaptée ; plan des paquets et tri stable en parallèle. |
| `src/ui/application/` | Déroulement de l'application, interfaces `InputSource` et `View`, classe `SimulationRunner` (le thread de calcul), test qui compare avec et sans workers (`Benchmark`) et historique de ses bilans (`BenchmarkHistory`). |
| `src/ui/navigation/` | Classe `UiController` : clavier, souris et changement d'écran. |
| `src/ui/map/` | Caméra, scène 3D (`SceneBuilder`), son décor (`BuildBackdrop`) et formes de la 2D, animations des pouvoirs et du feu (`BuildEffects`), lecture des trajets et texte du panneau d'une case. |
| `src/ui/presentation/` | Formulaire des réglages, apparence des espèces, graphiques et placement. |
| `src/render/platform/` | Fenêtre Windows, clavier et souris. |
| `src/render/renderer/` | Classe `Win32Renderer` : choisit ce qu'il faut dessiner. |
| `src/render/painters/` | Une fonction de dessin par écran ou élément. |
| `src/render/gdi/` | Classe `Canvas` : image en mémoire, fonds, textes, boutons et polices. |
| `src/render/gpu/` | Classe `GpuScene` : Direct3D 11 remplit les polygones de la vue 3D, Direct2D dessine les animaux de la vue 2D. Classe `EffectPainter` : les animations, avec Direct2D. |
| `src/app/main.cpp` | Assemblage des objets et boucle principale. |
| `tests/` | Tests du monde, des animaux, de la simulation et de la logique d'interface. |

### Trois couches

| Cible CMake | Contenu | Dépend de |
| --- | --- | --- |
| `ecosim_core` | Moteur : monde, animaux, simulation, horloge | bibliothèque standard |
| `ecosim_ui` | Logique d'interface en C++ pur | `ecosim_core` |
| `EcoSim` | Fenêtre, entrées, dessin Win32/GDI, Direct3D 11 et Direct2D | `ecosim_ui`, `user32`, `gdi32`, `d3d11`, `dxgi`, `d2d1`, `d3dcompiler` |

Les tests ne compilent aucun code Windows. Le moteur peut être construit seul avec `cmake --build cmake-build-debug --target ecosim_core`. Un autre rendu doit implémenter `View` et `InputSource`.

Le découpage privilégie la **simplicité** : `UiController` regroupe la navigation de tous les écrans, et la 2D comme la 3D sont choisies par une simple condition. Ajouter une vue demande de modifier le contrôleur et le rendu.

### Ajouter une espèce

1. Créer une classe dérivée de `Herbivore` si elle broute, de `Predator` si elle chasse (en précisant son régime avec `Eats`), ou d'`Animal` sinon, avec ses caractéristiques fixes (`SpeciesTraits`, portée et repos compris), sa chance de naissance de départ et, dans `species_style.cpp` et le dessin, l'apparence de chaque sexe.
2. Ajouter sa valeur à `AnimalKind` et augmenter `SpeciesCount` (`animal.ixx`).
3. Ajouter son entrée au catalogue (`src/animals/species.cpp`) : noms, population de départ, réglages proposés et classe.
4. Ajouter son apparence (`src/ui/presentation/species_style.cpp`) : couleur, silhouette, nom de l'instinct et limites de saisie.

Les réglages, les statistiques, les graphiques, le panneau d'une case et les cartes parcourent le catalogue. Une colonne s'ajoute à l'accueil, dont la lisibilité est alors à vérifier. Les préréglages nomment les espèces qu'ils modifient. Les proies (`IsPrey`) jouent en premier ; chacune n'est chassée que par les espèces dont `Eats` la désigne.

## Documentation

La documentation est générée avec **Doxygen** (Python est aussi nécessaire, pour le filtre des modules). Depuis la racine du projet :

```powershell
doxygen Doxyfile
```

Ouvrez ensuite `docs/doxygen/html/index.html`. Les pages d'explication se trouvent dans `docs/` : vue d'ensemble, fonctionnement, architecture, diagrammes détaillés et notions de C++. Les diagrammes sont régénérés avec `python docs/generate_diagrams.py`. Les commentaires des fichiers `.ixx` décrivent chaque classe et fonction visible ; les éléments oubliés sont signalés dans `docs/doxygen-warnings.log`.

Les membres privés et les aides internes sont eux aussi commentés, sans apparaître dans le site. Un second contrôle les vérifie ; son journal, `docs/doxygen-verification.log`, doit rester vide :

```powershell
doxygen Doxyfile.verification
```

## Conventions de code

Un paramètre en lecture seule ne dit pas comment l'appelant range ses données : une suite d'éléments se passe en `std::span<const T>` et un texte en `std::string_view`. Ils acceptent un `std::vector`, un `std::array`, une `std::string` ou un littéral, sans copie. Les données possédées restent des `std::vector` et des `std::string`, et un paramètre modifié reste `std::vector<T>&`.

Deux précautions. Une `std::string_view` ne survit pas à l'appel : elle n'est jamais gardée dans un membre, et une fonction Windows qui attend un texte terminé par un zéro reçoit une `std::string` copiée (voir `Win32Window`). Un `std::span` ne se construit pas depuis une liste entre accolades : l'appelant nomme alors un `std::array`.

Toute fonction qui renvoie un résultat sans rien modifier (accesseurs, fonctions const, fabriques, calculs) est `[[nodiscard]]` : ignorer sa valeur ne compile pas. Un accesseur qui ne fait que lire un membre est `noexcept`. Les modèles sont contraints par des concepts, vérifiés à la compilation : `PerSpecies` exige un type constructible sans argument (`std::default_initializable`), `StableSortInPackets` un comparateur valide (`std::strict_weak_order`), et le formulaire des réglages n'accepte que des `int` ou des `bool` (`SettingValue`). Le test `concepts_test.cpp` le vérifie avec des `static_assert`.

Les accesseurs portent le nom de ce qu'ils donnent, sans préfixe `Get` : `animal.Energy()`, `world.At(position)`, `cell.Ground()`. Un nom qui serait celui d'un type ou d'une constante de la classe est remplacé par un nom plus précis : `Gender()` (le type est `Sex`), `Genome()` (le type est `Genes`), `Trajectory()` (le type est `Path`), `CellUnder()` (le type est `Position`), `Characteristics()` (les espèces ont une constante `Traits`), `EnergyCapacity()` (la constante est `MaxEnergy`), `Map()` (le type est `World`), `Ground()` (le type est `Terrain`) et `Zone()` (le type est `Biome`). Les mutateurs gardent `Set` : `SetVegetation`, `SetGender`.

Les réglages vrai ou faux (`thirstEnabled`, `geneticsEnabled`, `workersEnabled`) sont des `bool` ; le formulaire de l'accueil les saisit comme 0 ou 1 grâce à une lecture et une écriture par réglage (`SettingField::read` et `write`).

Avec Clang, le code est compilé avec `-Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Woverloaded-virtual` et `-Werror` ; les tests, sans `-Wpedantic` (les macros de Catch2 l'enfreignent). Sous MSVC, la configuration reste `/W2 /WX`, non vérifiée.

Les textes sont en UTF-8. Seule exception : les fonctions Windows attendent des caractères larges. La conversion en `std::wstring` est faite uniquement dans `src/render/gdi/canvas.cpp` ; les noms de police et de classe de fenêtre, passés directement à Windows, restent des littéraux `L"…"`.

## Lancer les tests

Après configuration avec `-DECOSIM_BUILD_TESTS=ON` :

```powershell
cmake --build cmake-build-debug --parallel
ctest --test-dir cmake-build-debug --output-on-failure
```

Sous Windows, CTest exécute toute la suite Catch2 dans un test nommé `EcoSimSuite`. Pour voir le nombre de cas et d'assertions exécutés :

```powershell
.\cmake-build-debug\tests.exe --reporter compact
```
