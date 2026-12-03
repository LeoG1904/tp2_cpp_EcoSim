# Comprendre l'architecture {#architecture}

## Le trajet d'une image

La boucle principale (`src/app/main.cpp`) répète ces étapes tant que la fenêtre est ouverte. Les
générations sont calculées par un **second thread**.

```
  clavier et souris
        |
        v
  Win32Input       lit les touches et les clics
        |
        v
  UiController     choisit une action : Pause...
        |
        v
  Application      applique l'action et demande          THREAD DE CALCUL
        |          à l'horloge combien simuler
        |  -------- demande de générations --------->  SimulationRunner
        |                                             fait avancer Simulation
        |  <------- dernière photo publiée ----------  SimulationSnapshot
        v
  Win32Renderer    dessine la photo
```

Le calcul ne dépend donc pas du dessin : à la vitesse x10, ecosim::SimulationClock demande
simplement dix fois plus de générations par seconde.

## Les deux threads

| Thread | Son travail |
| --- | --- |
| Principal | clavier, souris, horloge et dessin |
| De calcul | ecosim::SimulationRunner : fait avancer la simulation |

- Après sa création, **seul le thread de calcul touche à ecosim::Simulation**.
- Les autres lui **demandent** des générations (ecosim::SimulationRunner::Request), l'ajout
  d'un animal (ecosim::SimulationRunner::Add) ou un pouvoir divin
  (ecosim::SimulationRunner::Invoke) ; il traite ces deux derniers entre deux générations, dans
  l'ordre des demandes.
- Il publie des **photos** (ecosim::SimulationSnapshot) : des copies qui ne changent plus. Le
  thread principal les lit sans risque pendant que le calcul continue.
- Un `std::mutex` protège seulement l'échange : les demandes, le pointeur vers la
  dernière photo et l'état du thread. La copie elle-même se fait hors du verrou.
- Le thread dort tant que rien n'est demandé (`std::condition_variable_any`). C'est un
  `std::jthread` : sa destruction lui demande de s'arrêter et attend la fin de la génération en
  cours.

La fenêtre répond ainsi pendant le calcul. Ce thread ne calcule pas une génération plus vite à
lui seul : c'est le rôle des workers.

## Le fond de la carte 2D

ecosim::GroundCache, propriété de ecosim::Win32Renderer, garde dans sa propre image le sol de la
vue 2D. À chaque image, il relève la couleur et le palier des cases visibles, et de leurs voisines
à cause des ombres. Avec le même zoom, la même position et les mêmes tailles, seules les cases
dont la couleur a changé sont repeintes dans l'image gardée, qui est ensuite recopiée : rien ne
dépasse du rectangle d'une case. Tout est redessiné si un palier ou un biome diffère, car les ombres en
dépendent (un feu, lui, ne repeint que sa case), ou quand le sol est calculé pixel par pixel (cases de moins de 4 pixels). Pour que peu
de cases changent à la fois, la couleur d'une prairie ne suit l'herbe que par paliers
(ecosim::ShownVegetation) ; la simulation, elle, garde la quantité exacte. Comparer les cases elles-mêmes
évite de dépendre d'un numéro de génération : un ajout d'animal, un pouvoir divin ou une nouvelle
partie ne posent aucune question particulière.

Avec la carte graphique, le fond reste dessiné par GDI, et Direct2D dessine les animaux. Son image est relue (GetDIBits) et gardée
dans la mémoire de la carte graphique seulement quand ecosim::GroundCache::Version a changé, c'est-à-dire
au plus une fois par génération. À chaque image, la carte graphique recopie ce fond, dessine les
animaux par-dessus (ecosim::BuildFlatShapes, ecosim::GpuScene::DrawShapes), puis l'image est copiée
dans celle de ecosim::Canvas. Le cadre de la case choisie est dessiné ensuite par GDI.

## Le test avec et sans workers

ecosim::Benchmark décrit le test : sa durée, sa graine commune et la partie en cours. Il ne
calcule rien. ecosim::Application lance les deux parties l'une après l'autre avec un
ecosim::SimulationRunner, à la vitesse ecosim::BenchmarkSpeed, et ne demande jamais plus de
générations que la durée choisie. Le thread de calcul garde une mesure par génération
(ecosim::SimulationRunner::Samples), publiée en même temps que la photo : plusieurs générations
calculées entre deux images gardent ainsi chacune leur temps.

À la fin, ecosim::SameOutcome vérifie que les deux parties sont identiques. L'application
prévient alors la source des commandes (ecosim::InputSource::ShowBenchmarkResults), qui fait
afficher le bilan. Le résumé des mesures (ecosim::Summarize) est en C++ pur, donc testé sans
fenêtre ; seul le dessin du bilan est dans `src/render`.

### L'historique des tests

ecosim::BenchmarkHistory garde le bilan de chaque test fini (ecosim::MakeRecord) : au plus
ecosim::MaxHistoryRecords, le plus ancien étant oublié. ecosim::Application l'y range dès la fin du
test, avant que l'utilisateur quitte l'écran du bilan, puis l'écrit dans son fichier texte
(ecosim::BenchmarkHistory::Save, qui renvoie un `std::expected` : rien si c'est écrit, sinon la cause,
ecosim::HistoryError). Le fichier est lu à la création de l'objet : un fichier absent ou
abîmé donne une liste vide, ou la partie lisible, sans jamais empêcher de démarrer. Le nouveau
fichier est écrit à côté, puis remplace l'ancien : une coupure ne laisse pas un fichier à moitié écrit.

ecosim::UiController connaît l'historique pour retrouver les lignes cliquées. Il gère seul la navigation :
liste, bilan ouvert (ecosim::UiController::OpenedRecord) et défilement à la molette. Le dessin est dans
`src/render` (ecosim::DrawHistoryScreen). Un bilan rouvert est refait en ecosim::Benchmark fini
(ecosim::ToBenchmark) : l'écran de fin de test sert alors tel quel, avec son tableau et ses courbes.

## Les workers

ecosim::WorkerPool garde des threads créés **une seule fois**, qui dorment entre deux travaux.
Le thread de calcul découpe une liste en paquets, dont ecosim::PacketSize adapte la taille au
travail (environ ecosim::PacketsPerThread par thread, au moins ecosim::MinAnimalsPerPacket
animaux). Il ne réveille qu'un worker de moins que de paquets. Chacun, lui compris, prend le
paquet suivant tant qu'il en reste (un compteur `std::atomic`). Il continue quand tous ceux qui
ont rejoint le travail ont fini ; un worker pas encore réveillé n'est pas attendu.

```
  Temps 1, en parallèle : rien n'est modifié
     chaque thread lit tous les animaux et n'écrit que ses résultats, à leur rang
            |
        on attend tout le monde
            |
  Temps 2, sur le thread de calcul
     les résultats sont appliqués dans l'ordre de la liste
```

Ce découpage sert **aux décisions**, **aux déplacements** et **aux poussées des collisions**.
Pour les déplacements, le temps 1 modifie une seule chose : chaque thread fait avancer les animaux
de son paquet (ecosim::Animal::Advance()), qui ne changent qu'eux-mêmes et lisent la carte. Les
décisions sont **toutes** prises avant, dans un travail à part : aucune ne peut lire un animal en
train de bouger. Les paquets ne sont pas des zones de la carte : chaque thread voit tous les
animaux, il ne se pose donc aucun problème de frontière. Comme l'ordre d'application ne dépend pas du thread le plus rapide, la partie est
identique avec ou sans workers. Une erreur dans un paquet est rapportée au thread de calcul.

Le dessin a son **propre groupe** de workers, créé à la première image de la carte par
ecosim::Win32Renderer. Il est à part de celui de la simulation, car ecosim::WorkerPool::Run n'accepte
qu'un appelant à la fois : le thread de calcul pour l'un, le thread principal pour l'autre.
ecosim::PlanPackets donne le découpage que ecosim::RunInPackets applique ; chaque paquet range ses
résultats à part, puis ils sont réunis dans l'ordre des paquets, ce qui rend le résultat identique
quel que soit le nombre de threads. ecosim::StableSortInPackets trie de la même façon : morceaux
triés à part, puis fusionnés deux à deux ; le résultat est celui de `std::stable_sort`.

## Qui fait quoi : les threads et les workers

Ce schéma réunit les trois parties précédentes. Chaque colonne correspond à un thread :

- le **thread principal**, celui de `main()`, à gauche ;
- le **thread de calcul**, au centre ;
- les **workers**, à droite, en deux groupes : celui de la simulation et celui du dessin.

Chaque étape donne son nom, la fonction du code qui la réalise et ce qu'elle fait. Une étape
qui s'étend sur deux colonnes est partagée en paquets entre le thread de calcul et les
workers. Les cadres en pointillés regroupent les étapes répétées, et les flèches rouges
montrent les seuls échanges entre les deux threads : les demandes et les photos.

@image html fils_et_workers.svg "Qui fait quoi : le thread principal, le thread de calcul et les workers" width=100%

<a href="fils_et_workers.svg" target="_blank">Ouvrir ce schéma en grand</a>

Le thread principal ne fait jamais avancer la simulation : il demande des générations et dessine
la dernière photo publiée, sans attendre la suivante. Seules trois étapes de la simulation sont
confiées aux workers : décider, avancer et calculer les poussées. Le dessin a son propre groupe de
workers (voir « La 3D »). Dans ces étapes, chaque animal ne modifie
que lui-même. Tout ce qui modifie plusieurs animaux ou la carte reste sur le thread de calcul,
dans un ordre fixe.

## Les liens entre les classes

Les diagrammes suivent la notation UML ; leur légende est en bas de chaque image. Les deux
vues d'ensemble ci-dessous montrent les classes, quelques structures importantes et leurs
liens. Une classe qui implémente une interface a aussi les liens de cette interface : ils ne
sont pas redessinés. Les types et les membres au complet sont dans les
[diagrammes détaillés](@ref diagrammes).

### De l'application au moteur

@image html classes_application.svg "De l'application au moteur" width=100%

<a href="classes_application.svg" target="_blank">Ouvrir ce diagramme en grand</a>

Les flèches vont toujours du haut vers le bas ou restent dans leur couche : le moteur ne
connaît ni l'interface ni l'affichage. ecosim::Application ne parle à Windows qu'à travers
ecosim::InputSource et ecosim::View.

À chaque image, ecosim::Win32Renderer crée un ecosim::Canvas. Les fonctions de dessin y
travaillent en mémoire, puis le résultat est copié d'un coup dans la fenêtre, ce qui évite
le scintillement.

### Le moteur

@image html classes_moteur.svg "Le moteur de simulation" width=100%

<a href="classes_moteur.svg" target="_blank">Ouvrir ce diagramme en grand</a>

ecosim::Simulation possède la carte, les animaux et les statistiques. Les animaux ne la
connaissent pas : ils perçoivent leur entourage par ecosim::Habitat, implémentée par
ecosim::GridHabitat, que la simulation crée à chaque génération. Les chemins vers l'eau
(ecosim::WaterRoutes) sont au contraire calculés à la création de la simulation (et de nouveau
après un pouvoir « source »), qui les prête à l'habitat quand la soif est active.

Les espèces sont décrites dans un catalogue, ecosim::SpeciesCatalog() : une fiche
ecosim::SpeciesInfo par espèce, avec son nom, ses valeurs de départ et la fonction
qui crée ses animaux. Les réglages et la simulation parcourent ce catalogue au lieu de
nommer chaque classe.

## Trois choix de conception

### 1. L'héritage pour les espèces

ecosim::Simulation manipule des ecosim::Animal sans savoir s'il s'agit d'un cerf, d'un lapin,
d'un loup ou d'un renard. Chaque animal choisit sa direction (ecosim::Animal::Steer) et agit
(ecosim::Animal::Act) à sa façon. C'est le **polymorphisme**.

L'héritage a deux niveaux, et deux familles :

- ecosim::Herbivore réunit ce que les herbivores font de la même manière, fuir et brouter ;
  ecosim::Deer et ecosim::Rabbit ne gardent que leurs différences ;
- ecosim::Predator réunit la poursuite et la capture ; ecosim::Wolf y ajoute la meute, et
  ecosim::Fox son régime.

Chaque chasseur dit ce qu'il mange avec ecosim::Animal::Eats. La simulation s'en sert pour
trouver ses proies, et pour qu'un herbivore ne fuie que ceux qui le mangent.

Ce qui définit une espèce est rangé dans sa classe, en constantes (ecosim::SpeciesTraits). Ce
que l'utilisateur règle est à part (ecosim::AnimalOptions), et chaque petit en hérite.

### 2. L'interface Habitat

Un animal a besoin de savoir ce qui l'entoure, mais pas de connaître toute la simulation. Il
passe par ecosim::Habitat. On peut ainsi tester une espèce seule avec un faux habitat.

En interne, la simulation range les animaux **par case** : pour trouver ses voisins, un animal
ne regarde que les cases proches au lieu de parcourir toute la population. Ce rangement sert
aussi aux collisions, qui écartent les corps superposés (ecosim::GridHabitat::Separate), et à la
formation des couples (ecosim::GridHabitat::FormCouples).

### 3. Les interfaces InputSource et View

ecosim::Application ne connaît ni Windows ni le dessin : seulement ecosim::InputSource et
ecosim::View. Les tests les remplacent par de fausses versions et vérifient la pause ou le
redémarrage **sans ouvrir de fenêtre**.

## La navigation entre les écrans

ecosim::UiController regroupe la navigation de tous les écrans. Une version précédente la
découpait en plusieurs classes, plus proche des principes SOLID mais plus longue à suivre.
Le projet a privilégié la simplicité : ajouter un écran demande de modifier ce contrôleur et
le rendu.

## La 2D

ecosim::FlatView calcule où la carte apparaît à l'écran : vue d'ensemble, zoom et déplacement.
La même vue sert au dessin et aux clics, qui restent ainsi toujours d'accord.

## Les animations

ecosim::Application garde les pouvoirs en cours d'animation (ecosim::PowerEffect). À chaque image,
avant l'action de l'utilisateur, elle les fait vieillir avec le temps réel (ecosim::AgeEffects),
même en pause (mais pas pendant la confirmation de sortie), et confie au thread de calcul ceux qui atteignent leur impact
(ecosim::ImpactTimeOf). Elle les prête à l'affichage dans ecosim::PlaybackState, avec le temps
écoulé qui fait bouger les flammes.

ecosim::BuildEffects produit la liste des formes à dessiner (ecosim::EffectSprite) : halos, disques,
anneaux, traits et flammes, avec leur transparence. Il anime les cases en feu et en cendres de la
carte, puis les pouvoirs. Les détails des particules sont recalculés à chaque image à partir de leur
numéro et de leur âge : rien n'est gardé en mémoire, et tout est en C++ pur, testé sans fenêtre.

ecosim::EffectPainter, propriété de ecosim::Win32Renderer, les dessine avec Direct2D sur la surface
GDI de l'image, entre la carte et les boutons. Seul le rectangle qui contient les formes est traité.

## La 3D

La 3D se fait en deux temps. Le **processeur** construit la scène : ecosim::OrbitCamera projette
chaque point de l'espace sur l'écran, et ecosim::BuildScene produit une liste de polygones, rangés
**du plus loin au plus proche** (algorithme du peintre) : les objets proches recouvrent les autres.
La **carte graphique** remplit ensuite ces polygones, avec Direct3D 11 (ecosim::GpuScene). La 2D
utilise Direct2D pour les animaux.

La caméra est figée une fois par image (ecosim::OrbitCamera::Frame, qui donne une ecosim::CameraFrame) :
ses axes et sa position ne sont pas recalculés à chaque point projeté. Une scène en projette plus
d'un million.

Sur une carte plate, le sol ne cache rien : il est dessiné en premier, puis les volumes. Avec du
relief, les cases sont rangées de la plus lointaine à la plus proche, et chacune est dessinée
avec ses flancs puis ce qu'elle porte. L'écart à la caméra compté en colonnes plus lignes donne
un ordre sûr : une case n'en cache jamais une qui est dessinée après elle. Un animal est rattaché
à la plus proche des cases qu'il recouvre sans être plus haute que la sienne.

Pour viser une case, ecosim::OrbitCamera::PickCell descend le rayon de la souris palier par
palier : ecosim::InputSource lui transmet donc la carte affichée.

### Le décor

ecosim::BuildBackdrop produit à part les polygones du décor : ciel, soleil, nuages, mer, vagues et
rivage. ecosim::GpuScene les dessine **avant** ceux de la carte, sans les recopier avec eux.
Le décor ne lit que la caméra, la carte (sa taille et la place de son eau), le temps réel et la
saison : la simulation l'ignore, et il se teste sans fenêtre.

- L'horizon est placé au-dessus du coin le plus lointain de la carte (ecosim::HorizonLine) : la
  perspective exacte le mettrait presque toujours hors de l'image, la caméra regardant vers le bas.
- Le ciel et la mer sont des bandes de couleur unie ; les nuages et le soleil, des ellipses de
  douze côtés faites de deux polygones. La carte graphique n'utilisant pas la transparence, leurs
  halos sont des couleurs mélangées à celle du ciel.
- Les vagues et les rivages sont posés sur le plan de l'eau : ils suivent la caméra comme le reste
  de la scène.
- L'eau au plus bas (ecosim::IsLowWater), mer comme lacs, n'a pas de dalle dans la scène : le décor
  la dessine, juste sous le sol (ecosim::WaterDrop). Autour de chaque case de terre qui la touche,
  trois ronds de plus en plus petits (deux hauts-fonds puis l'écume) se recouvrent et dessinent un
  rivage arrondi (ecosim::AddShoreDisc). La scène y ajoute les flancs des cases qui touchent l'eau
  et le sable des plus basses.
- L'eau en hauteur, créée par une source, est cachée au décor par le sol : la scène la dessine, avec
  les mêmes teintes (ecosim::WaterLookOf) et les mêmes ronds, coupés à sa case.
- Sur une île, la mer de la carte se prolonge dans celle du décor, au même niveau.
- Sans île, la carte est posée sur un socle, la mer plus bas (ecosim::SeaDepth). Le décor ajoute la
  surface de chaque lac, de la couleur de la mer vue au même endroit de l'image, et coupe les ronds
  aux bords de la carte.
- Les rivages, le socle, les surfaces des lacs et le découpage du fond grossissent avec la carte.
- Un fond sombre sous les cases qui ont une dalle garde le quadrillage, que la mer teinterait sinon.
  Il est découpé autour de l'eau au plus bas.

### La construction de la scène sur plusieurs threads

ecosim::SceneBuilder construit la scène par étapes, chacune partagée en paquets (ecosim::RunInPackets)
entre le thread principal et les workers du dessin :

1. les cases sont rangées du plus loin au plus proche, quand il y a du relief (ecosim::StableSortInPackets) ;
2. chaque animal est modélisé en blocs, indépendamment des autres ;
3. chaque case prépare ce qu'elle porte : ses touffes d'herbe, son arbre ou son rocher ;
4. chaque paquet de groupes projette ses polygones dans sa propre liste ;
5. les listes sont recopiées l'une après l'autre dans la liste finale, elle aussi en parallèle.

Seuls de petits calculs de places restent sur un seul thread : compter les objets de chaque groupe
avant de les écrire. Chaque objet connaît ainsi sa place, et deux threads n'écrivent jamais au même
endroit. Le résultat est identique, polygone pour polygone, à celui d'un seul thread ; des tests le
vérifient sur des cartes avec et sans relief.

Réserver puis rendre à Windows plusieurs dizaines de mégaoctets à chaque image coûtait presque autant
que construire la scène. ecosim::SceneBuilder garde donc ses tampons d'une image à l'autre : les
listes, les objets et la mémoire de leurs blocs. Après la première image, plus aucune réservation tant
que la carte ne grandit pas. ecosim::Win32Renderer en possède un ; ecosim::BuildScene, qui en crée un
neuf à chaque appel, sert surtout aux tests.

### Le remplissage par la carte graphique

ecosim::GpuScene est dans `src/render`, comme tout ce qui touche à Windows. Elle ne change pas la
construction de la scène, qui reste en C++ pur dans `src/ui` et se teste sans fenêtre.

1. Chaque polygone est découpé en triangles (ecosim::Triangulate). Une touffe d'herbe n'est pas
   convexe : un simple éventail ne la couvrirait pas. Ce découpage se fait par blocs de polygones sur
   les workers du dessin.
2. Les sommets, en pixels, sont écrits par lots dans la mémoire de la carte graphique. La place de
   chaque polygone dans le lot est calculée d'avance : les workers écrivent chacun à leur place. Un petit
   programme de sommets les place sur l'image, un petit programme de pixels leur garde leur couleur.
3. La carte graphique remplit les triangles **dans l'ordre de la liste**, sans tampon de profondeur :
   c'est l'ordre du peintre qui décide de ce qui est recouvert.
4. L'image est lue puis copiée dans celle de ecosim::Canvas, où GDI dessine les textes, les
   boutons et les panneaux par-dessus.

La carte graphique utilisée est celle que Windows choisit par défaut (voir le graphique plus bas). Si elle est absente, ou si
une étape échoue, ecosim::GpuScene::IsAvailable devient faux : la 3D est alors dessinée avec GDI,
comme avant. Le dessin logiciel de Direct3D n'est jamais utilisé, car il serait plus lent que GDI.
Les deux méthodes remplissent les mêmes polygones, mais pas exactement les mêmes pixels au bord :
environ 2 % des pixels diffèrent sur une carte de 48 × 27.

## Les performances

Les graphiques sont tracés d'après les mesures de `docs/perf_data.json`, qui garde aussi leurs
conditions : version `Release`, image de 1920 × 1080 dessinée hors écran, médianes de plusieurs
exécutions. Les durées servent à comparer les méthodes entre elles. Les trois premiers graphiques de la 3D
datent d'avant le calcul de la scène sur plusieurs threads : un seul thread construisait la scène.

### L'image 3D, avec GDI et avec Direct3D

@image html perf_3d.svg "Durée d'une image 3D selon la taille de la carte" width=100%

<a href="perf_3d.svg" target="_blank">Ouvrir ce graphique en grand</a>

### Quel processeur graphique

@image html perf_3d_comparaison.svg "3D : GDI, Direct3D sur le processeur graphique intégré, Direct3D sur la carte dédiée" width=100%

<a href="perf_3d_comparaison.svg" target="_blank">Ouvrir ce graphique en grand</a>

L'ordinateur des mesures a deux processeurs graphiques. ecosim::GpuChoice::Default laisse Windows
choisir : c'est le processeur graphique intégré à Intel. ecosim::GpuChoice::Discrete prend celui qui
a le plus de mémoire vidéo : la carte dédiée NVIDIA. En 3D, les deux sont proches : la carte dédiée est plus rapide à 24 × 14, 48 × 27, 300 × 300, plus lente à 100 × 100, 150 × 150 et équivalente ailleurs (à 10 % près).
La carte dédiée varie aussi davantage d'une exécution à l'autre. L'application garde le choix de
Windows, et ecosim::GpuChoice::Discrete ne sert qu'aux mesures.

### L'image 2D

@image html perf_2d_comparaison.svg "2D : GDI, Direct2D sur le processeur graphique intégré, Direct2D sur la carte dédiée" width=100%

<a href="perf_2d_comparaison.svg" target="_blank">Ouvrir ce graphique en grand</a>

Les animaux de la 2D sont des disques et des traits (ecosim::BuildFlatShapes). Direct2D les dessine
sur le fond gardé dans la mémoire de la carte graphique (ecosim::GpuScene::DrawShapes), avec des bords
lissés. Le gain est faible sur une petite carte, car la carte graphique recopie et relit une image
entière à chaque image, et grand sur une grande.

### Où passe le temps avec Direct3D

@image html perf_3d_repartition.svg "Répartition du temps d'une image 3D avec Direct3D" width=100%

<a href="perf_3d_repartition.svg" target="_blank">Ouvrir ce graphique en grand</a>

La construction de la scène par le processeur reste la plus grosse part, et plus encore sur une
grande carte : la carte graphique ne coûte plus que quelques pourcents. Elle regroupe la création
des objets, leur tri, le calcul des coins des blocs et la projection des points.

### L'image 3D avec les workers

@image html perf_3d_parallele.svg "Image 3D avec Direct3D : un seul thread, puis les workers" width=100%

<a href="perf_3d_parallele.svg" target="_blank">Ouvrir ce graphique en grand</a>

@image html perf_3d_workers.svg "Construction de la scène 3D selon le nombre de workers" width=100%

<a href="perf_3d_workers.svg" target="_blank">Ouvrir ce graphique en grand</a>

La construction de la scène (voir « La construction de la scène sur plusieurs threads ») et l'écriture des
sommets sont partagées entre les threads, et la scène garde ses tampons d'une image à l'autre
(ecosim::SceneBuilder). À 300 × 300, l'image passe de 163,5 à 38,5 ms
(×4,2), et de ×1,2 à ×4,3 selon la taille.
L'image est identique pixel pour pixel. Le gain cesse de croître vers 7 à 11 workers : tri, calcul des places et
mémoire ne se partagent pas, ou peu. Il reste du même ordre quand la simulation tourne en même temps sur ses propres workers.
La 2D n'y gagne presque rien : son image est faite par Direct2D, sur un seul thread.

### Le calcul d'une génération

@image html perf_generation.svg "Durée d'une génération, sans et avec les workers" width=100%

<a href="perf_generation.svg" target="_blank">Ouvrir ce graphique en grand</a>

Les workers (voir la partie « Les workers ») répartissent les décisions, les déplacements et le calcul
des poussées. Le gain croît avec le nombre d'animaux, car un partage ne se fait qu'au-delà de 64
animaux et coûte un peu de synchronisation.

## Limites techniques

- Le rendu utilise Win32/GDI, Direct3D 11 et Direct2D : il ne fonctionne que sous Windows.
- La vitesse d'une espèce ne coûte pas d'énergie ; seul l'écart dû au gène de vitesse en coûte.
- Les obstacles ne bloquent pas la vue des animaux.
- La 3D n'a ni textures ni éclairage dynamique.
- Les grandes cartes sont lentes, surtout en 3D, qui dessine toutes les cases.
- Les préréglages sont conçus pour les quatre espèces actuelles.

## Compilation

CMake construit trois cibles qui correspondent aux couches.

| Cible | Contenu | Dépend de |
| --- | --- | --- |
| `ecosim_core` | moteur | bibliothèque standard |
| `ecosim_ui` | interface | `ecosim_core` |
| `EcoSim` | affichage Windows | `ecosim_ui`, `user32`, `gdi32`, `d3d11`, `dxgi`, `d2d1`, `d3dcompiler` |

Les tests ne compilent aucun code Windows. Ils sont dans le dossier `tests/`, organisé comme
`src/`.
