# Comment fonctionne la simulation {#fonctionnement}

## Le monde

La carte est une **grille**, dont la largeur et la hauteur se choisissent à l'accueil (10 × 10 au
minimum). Chaque case a un terrain, une quantité d'herbe de 0 à 100 et une hauteur de 0 à 8
paliers ; avec les [biomes](@ref biomes), une prairie a aussi un milieu. Les populations de départ
suivent la surface (ecosim::ResizeMap).

| Terrain | Les animaux peuvent y aller ? | L'herbe y repousse ? |
| --- | --- | --- |
| Prairie | oui | oui |
| Eau | non | non |
| Obstacle | non | non |

Les animaux, eux, **ne sont pas enfermés dans les cases** : ils ont une position libre. La case
d'un animal est simplement celle qui se trouve sous lui. Plusieurs animaux peuvent partager
une case.

## La carte naît de deux reliefs

ecosim::GenerateRandomWorld() ne tire pas chaque case séparément : elle construit des reliefs
**continus**, par « bruit de valeur ».

```
  1. Des valeurs au sort, tous les 8 cases, puis tous les 4
            |
  2. Lissage entre ces valeurs : les voisines se ressemblent
            |
  3. Île : la mer prend le bord et le large, l'altitude monte vers le centre
     Altitude : les creux deviennent de l'eau, les sommets des obstacles
     Humidité : elle fixe l'herbe de départ
            |
  4. Les prairies enfermées sont comblées
            |
  5. La terre est découpée en paliers selon l'altitude
            |
  6. Avec les biomes, l'humidité les répartit sur les prairies
```

Une partie se joue au départ sur une **île** : la mer occupe tout le bord, puis les cases les plus
au large, selon une côte que l'altitude rend irrégulière (ecosim::IslandSeaPercent). L'eau qui touche
la mer en fait partie. La mer est de l'eau comme une autre (ecosim::Cell::IsSea ne sert ni aux
animaux ni au dessin de ses cases) : les animaux n'y vont pas et boivent depuis les côtes. Toute
l'eau est dessinée de la même façon.

La part d'eau et d'obstacles suit les réglages, comptée sur la terre. Pour qu'aucun animal ne naisse enfermé, seule la
plus grande zone de prairies est gardée. Quand une carte est trop coupée, d'autres reliefs sont
essayés avant de combler.

## Le relief

La même altitude découpe la terre en paliers, jusqu'au réglage **Relief** (0 donne une carte
plate). Jusqu'à 4, ils ont des surfaces égales ; au-delà, la part de terre située sous une case est
élevée à la puissance relief / 4, ce qui resserre les sommets. En 3D, ecosim::HeightOfLevel() donne
leur hauteur et ecosim::SummitTint() leur couleur de roche et de neige. L'eau reste en bas. Un animal garde une position à deux coordonnées : sa
hauteur est celle de la case située sous lui. Elle ne joue que sur sa vitesse : un palier plus
haut à moins de ecosim::Animal::ClimbReach case devant lui ne lui en laisse que la part
ecosim::Animal::ClimbPace, la moitié.

## La soif

Quand la soif est active (ecosim::Simulation::HasThirst), chaque animal a de l'eau, de 0 à
ecosim::Animal::MaxHydration. Il en perd à chaque génération (deux fois plus dans le désert) et meurt à 0. À
ecosim::Animal::ThirstThreshold ou moins, il part boire et ne peut plus se reproduire. Passer sur une **berge**, une prairie
qui touche l'eau, remplit la jauge.

```
  À la création : depuis toutes les berges à la fois, on compte les pas vers chaque prairie
            |
       3   2   1   0 | eau
       4   #   2   1 | 0        # : obstacle
            |
  Un animal assoiffé vise la case voisine qui a un pas de moins
```

ecosim::WaterRoutes fait ce calcul à la création de la partie, et ne le refait que lorsqu'un
pouvoir « source » change le terrain. La carte ne gardant qu'une zone de
prairies reliées, il suffit d'une berge pour que tout le monde puisse boire. Sans aucune berge,
la soif reste active : personne ne peut boire.

## Une génération

ecosim::Simulation::Step() applique toujours les mêmes étapes, dans cet ordre.

```
  1. Repousse
     (après un incendie, le feu s'étend d'abord et les cendres vieillissent)
     chaque prairie qui ne brûle pas gagne de l'herbe (selon la saison et le biome, quand ils sont activés)
            |
  2. Dix petits pas, et à chacun :
     - les cerfs et les lapins décident tous, puis avancent
     - puis les loups et les renards décident tous, puis avancent et chassent
     (les herbivores mangent au dernier pas)
     (un animal qui passe sur une berge boit)
     - un petit pas sur trois : les animaux qui se superposent sont écartés
     - enfin, les couples se forment
     (ensuite, les animaux qui sont sur une case en feu meurent)
     (puis, pendant une peste, les malades contaminent leurs voisins, guérissent ou meurent)
            |
  3. Métabolisme
     chaque survivant vieillit, perd de l'énergie et, avec la soif, de l'eau
            |
  4. Reproduction
     les femelles en couple peuvent avoir une portée (chance ajustée par la saison)
            |
  5. Statistiques
     effectifs, herbe, naissances et morts
```

Les morts sont retirés et les nouveau-nés ajoutés **après** le parcours des animaux : un
nouveau-né n'agit qu'à la génération suivante, et personne n'est mis à jour deux fois.

Dans un groupe, **tout le monde décide avant que quiconque bouge**, puis **tout le monde avance
avant que quiconque agisse** (manger, chasser). Une décision ne modifie rien, et avancer ne
modifie que l'animal lui-même : ces deux temps peuvent donc être calculés par plusieurs threads à
la fois (voir la page @ref architecture). Les actions, elles, se font une par une. Ainsi, quand un
loup partage son repas, toute sa meute a déjà fait son pas. Chaque décision a son propre
hasard (ecosim::DecisionSeed), tiré de la partie, de l'animal et du moment : le résultat ne
dépend pas de l'ordre des calculs.

## Les collisions

Chaque animal a un **corps rond** : le lapin est le plus petit, le loup le plus gros. Après
**un petit pas sur trois** (ecosim::SeparationInterval), ecosim::GridHabitat::Separate() écarte
ceux qui se superposent. Le décompte part de la fin de la génération (ecosim::SeparatesAfter) :
sur dix petits pas, ce sont les 4e, 7e et 10e. Les animaux s'arrêtent donc toujours écartés.

- C'est une collision **souple** : on se pousse, sans jamais rester bloqué net. Un petit
  chevauchement peut subsister dans une foule.
- Entre deux écartements, les animaux se déplacent librement. Pour qu'ils ne se superposent pas
  aussitôt, chaque corps compte avec une **zone de contact** (ecosim::ContactMargin) : ils sont
  écartés jusqu'à laisser un petit vide entre leurs corps dessinés.
- Cette zone ne s'applique pas entre un chasseur et les proies qu'il mange : ils doivent pouvoir
  se toucher pour que la capture reste possible.
- Le plus petit recule davantage. Personne n'est poussé hors des prairies.
- Une poussée est limitée (ecosim::MaxPushPerSeparation) : dans une foule, personne n'est projeté.
- Les captures passent avant : une poussée ne sauve pas une proie déjà atteinte.

## Pourquoi 10 petits pas ?

Avec un seul déplacement par génération, les animaux sautaient d'un point à un autre. En
10 petits pas, chacun peut réagir en route : il **tourne progressivement**, contourne les
obstacles et change de cible. Le trajet est enregistré (ecosim::Path) ; l'écran le rejoue
ensuite de façon fluide.

## Les comportements

**Cerfs et lapins** (ecosim::Herbivore, la base commune des herbivores) :

- s'il est sur ses gardes et qu'un chasseur **qui le mange** est à 2 cases ou moins, il **fuit** ;
- sinon, s'il a soif, il **va boire** ;
- sinon, s'il est prêt à se reproduire et repère un partenaire, il **le rejoint** ;
- sinon, si l'herbe sous lui est suffisante, il **flâne** ;
- sinon, il **cherche** une herbe plus riche autour de lui, avec un peu d'hésitation.

Les deux espèces d'herbivores partagent ces règles, mais pas leurs atouts.

| Caractéristique fixe | Cerf (ecosim::Deer) | Lapin (ecosim::Rabbit) |
| --- | --- | --- |
| Reste brouter si l'herbe sous lui atteint | 30 | 5 : il se contente d'une herbe rase |
| Herbe qu'il ne peut pas brouter | les 5 derniers points | aucune |
| Herbe mangée au maximum par génération | 12 | 5 |
| Vitesse (% de case par génération) | 140 | 100 |
| Énergie perdue par génération | 1 | 1 |
| Eau perdue par génération | 3 | 2 |
| Âge maximum | 140 | 70 |
| Énergie pour se reproduire | 80 | 50 |
| Repas offert au chasseur | entier | la moitié |

L'herbe au ras du sol est donc **réservée aux lapins** : les cerfs ne peuvent pas leur retirer
toute leur nourriture.

Ces caractéristiques (ecosim::SpeciesTraits) **ne se règlent pas** : ce sont elles qui font
l'espèce. Les chasseurs ont aussi les leurs.

**Loups et renards** (ecosim::Predator, la base commune des chasseurs) :

- s'il a soif, il **va boire** ;
- sinon, prêt à se reproduire et un partenaire en vue, il **le rejoint** ;
- sinon, chacun **fonce** sur la proie la plus proche **parmi celles qu'il mange** (en forêt, elle
  se voit de moins loin) ;
- il capture une proie qu'il approche à moins de 0,45 case, **une fois par génération** au plus ;
- sans proie en vue, il **erre**.

| Caractéristique fixe | Loup (ecosim::Wolf) | Renard (ecosim::Fox) |
| --- | --- | --- |
| Proies | cerfs et lapins | lapins seulement |
| Distance de vue, avant l'instinct | 2,5 cases | 1,5 case |
| Vitesse (% de case par génération) | 80 | 110 |
| Énergie par proie entière | 25 | 35 |
| Énergie perdue par génération | 2 | 2 |
| Eau perdue par génération | 2 | 2 |
| Âge maximum | 200 | 200 |
| Énergie pour se reproduire | 80 | 70 |
| En groupe | peut chasser en meute | toujours seul |

Un lapin ne vaut qu'une demi-proie : un renard en tire 17 points d'énergie, un loup 12.

## Ce qui se règle

Chaque espèce n'a que trois réglages : son **nombre au départ**, sa **chance de naissance** et
son **instinct** (ces deux derniers forment ecosim::AnimalOptions).

| Instinct | Effet |
| --- | --- |
| Chance de fuir (cerfs et lapins) | Tirée à chaque génération : l'herbivore est sur ses gardes, ou non. |
| Esprit de meute (loups) | Voit plus loin, vise les côtés de la proie quand un autre loup est proche, rejoint le groupe et partage son repas. |
| Flair (renards) | La valeur s'ajoute à la distance de vue. |

La valeur 0 désactive l'instinct.

## Les saisons

Coupées au départ, elles se choisissent à l'accueil : 10, 25 ou 50 générations par saison.
ecosim::SeasonAt() donne la saison d'une génération, et ecosim::EffectsOf() ses effets.

| Saison | Repousse de l'herbe | Chance de naissance |
| --- | --- | --- |
| Printemps | 200 % | 150 % |
| Été | 130 % | 110 % |
| Automne | 70 % | 90 % |
| Hiver | 0 % | 50 % |

```
  Génération  1 .. 25     26 .. 50    51 .. 75    76 .. 100   101 ..
              printemps -> été ------> automne --> hiver -----> printemps
```

Les pourcentages valent 100 en moyenne : une année n'ajoute ni ne retire d'herbe ou de
naissances, elle les **déplace** d'une saison à l'autre (au plafond près : 100 d'herbe par case,
100 % de chance de naissance). L'herbe restant un nombre entier, ecosim::SeasonalGrowth()
répartit la quantité d'une saison entre ses générations : à 70 %, une repousse de 1 donne par
exemple 7 points en 10 générations. La saison de chaque génération est gardée avec ses mesures
(ecosim::PopulationSample) : l'écran s'en sert pour teinter le sol et le fond des courbes.

## Les biomes {#biomes}

Coupés au départ, ils s'activent à l'accueil. Une prairie est alors de la prairie ordinaire, de la
forêt, du désert ou un marais (ecosim::Biome) ; l'eau et les obstacles ne changent pas.
ecosim::EffectsOf() donne les effets de chaque biome (ecosim::BiomeEffects).

| Biome | Part des prairies | Ce qu'il change |
| --- | --- | --- |
| Prairie | 45 % | rien |
| Forêt | 25 % | une proie n'y est repérée qu'à la moitié de la distance ; on y avance à 80 % |
| Désert | 20 % | l'herbe n'y repousse qu'à 25 % ; la soif y monte deux fois plus vite |
| Marais | 10 % | l'herbe y repousse à 200 % ; on y avance à 50 % |

```
  Humidité des prairies, de la plus sèche à la plus humide
  |-- désert 20 % --|----- prairie 45 % -----|-- forêt 25 % --|-- marais 10 % --|
```

- **La même carte :** les biomes sont placés en dernier, d'après l'humidité qui fixe déjà l'herbe de
  départ, sans tirage au sort de plus. Une graine garde donc ses terrains, ses paliers et son herbe.
  Le désert est ainsi pauvre en herbe dès le départ, et le marais riche.
- **La forêt cache** les proies aux chasseurs qui les cherchent des yeux ; une proie à portée de
  capture est prise comme ailleurs.
- **La marche** dépend de la case où se trouve l'animal au début de son petit pas ; **la soif**, de
  celle où il finit sa génération.
- **Ce qu'ils ne changent pas :** les animaux ne choisissent pas leur biome et leur trajet vers l'eau
  l'ignore.

## Les pouvoirs divins

Sept actions (ecosim::GodPower) que l'utilisateur déclenche sur une case, entre deux générations,
avec ecosim::Simulation::Invoke. ecosim::StrikeCells() change la carte, puis
ecosim::StrikeAnimals() touche les animaux. ecosim::RadiusOf() donne la portée de chacune.

| Pouvoir | Portée (cases) | Sur la carte | Sur les animaux |
| --- | --- | --- | --- |
| Foudre | 1,5 | herbe grillée, cendres | ils meurent |
| Incendie | 1,5 | les cases s'allument | ceux d'une case en feu meurent |
| Pluie | 3 | herbe au maximum, ni feu ni cendres | eau au maximum |
| Manne | 3 | rien | énergie au maximum, repos terminé |
| Peste | 2 | rien | malades pendant 5 générations |
| Tornade | 2,5 | herbe arrachée | déposés au loin, sans mourir |
| Source | 1 | les prairies deviennent de l'eau | ceux qui sont dans l'eau rejoignent la prairie la plus proche |

```
  case allumée :  en feu 2 générations  ->  cendres 12 générations  ->  normale
                   |
                   à chacune, essaie d'allumer ses 4 voisines :
                   au moins 5 d'herbe, pas de cendres, chance selon le biome
```

Une case allumée par ses voisines ne propage le feu qu'à la génération suivante : le résultat ne
dépend pas de l'ordre de parcours de la carte. ecosim::SpreadFire() tire son hasard de la graine,
de la case et de la génération (ecosim::DecisionSeed) : la même partie, avec les mêmes pouvoirs aux
mêmes moments, redonne le même incendie, et le hasard du reste de la simulation n'est pas décalé.
La simulation ne parcourt la carte à la recherche du feu qu'après un incendie ou la foudre, et
seulement tant qu'il reste du feu ou des cendres. Un animal tué par un pouvoir n'est compté dans
aucune cause de mort.

### La peste

```
  sain  --contaminé-->  malade 5 générations  --50 %-->  mort
                                              \--50 %-->  guéri, immunisé
```

ecosim::SpreadPlague() est appelée une fois par génération, après la marche : les voisins sont
ceux de la fin du trajet. Chaque couple d'un malade et d'un animal sain à une case au plus a son
propre tirage, fixé par la graine, les deux identifiants et la génération : l'ordre de la liste des
animaux ne change rien. Les nouveaux malades ne contaminent qu'à la génération suivante. La
simulation ne l'appelle qu'après un pouvoir « peste », et seulement tant qu'il reste des malades.

### La tornade et la source

La tornade (ecosim::StrikeAnimals) tire pour chaque animal emporté une prairie à plus de deux
rayons de la case visée ; un numéro de lancer distingue deux tornades de la même génération. La
source remplace des prairies par de l'eau (ecosim::StrikeCells) : la simulation recalcule alors les
chemins vers l'eau (ecosim::WaterRoutes) et déplace les animaux qui ne sont plus sur une prairie.
Dans les deux cas, l'animal est posé d'un coup (ecosim::Animal::Place) : il n'est pas dessiné en
train de glisser.

Dans l'application, chaque pouvoir est précédé de son animation (ecosim::PowerEffect) : la
simulation ne le reçoit qu'au moment de l'impact (ecosim::ImpactTimeOf). Les animations n'utilisent
pas le hasard de la simulation.

## La génétique

Chaque animal porte trois gènes (ecosim::Genes), de 70 à 130 % de la valeur de son espèce.

```
  Mère  : vitesse 108   vue  94   taille 101
  Père  : vitesse  96   vue 103   taille  90
                  \          \          \
  chaque gène vient de l'un OU de l'autre, au hasard, puis mute de -5 à +5
                  |           |           |
  Petit : vitesse 111   vue 100   taille  88
```

- La **vitesse** allonge le trajet, la **vue** la distance de repérage, la **taille** le corps,
  la réserve, les bouchées, le repas offert au chasseur et le seuil de reproduction.
- Chacun a un **prix** en énergie (ecosim::Animal::UpkeepPercent) : sans lui, tous les
  animaux finiraient avec les valeurs les plus hautes.
- Personne ne choisit les bons gènes : ceux qui permettent de vivre et d'avoir des petits se
  retrouvent simplement plus souvent. C'est la **sélection**.

ecosim::InheritGenes() réalise l'héritage et ecosim::RandomFounderGenes() les différences du
départ. La génétique coupée, tous les gènes valent 100.

## Naître et mourir

| Règle | Valeur |
| --- | --- |
| Parents | une femelle et un mâle de la même espèce |
| Soif | un animal assoiffé ne se reproduit pas |
| Gènes du petit | chacun vient d'un des deux parents, puis mute |
| Âge minimal pour se reproduire | 5 générations |
| Énergie minimale pour se reproduire | fixée par l'espèce |
| Distance pour repérer un partenaire | 8 cases |
| Distance pour former un couple | 0,6 case |
| Petits par portée | cerf 1 à 2, lapin 2 à 5, loup 2, renard 1 à 3 |
| Repos après une portée | cerf 8, lapin 5, loup 45, renard 10 générations |
| Coût d'une portée pour chaque parent | 20 |
| Énergie du nouveau-né | 30 |
| Eau du nouveau-né | 50 (ecosim::Animal::NewbornHydration) : il naît assoiffé |
| Causes de mort | faim (énergie à 0), soif (eau à 0), vieillesse (âge maximum), capture |

À l'écran, le mâle est plus foncé et la femelle plus claire. Le cerf mâle porte des bois, le
loup une crinière, le renard un bout de queue blanc ; les oreilles du lapin sont bleues, celles
de la lapine roses.

Avant 5 générations, un animal est dessiné **jeune** : plus petit, avec une grosse tête, et le
même aspect pour les deux sexes (faon tacheté, lapereau et louveteau à petites oreilles,
renardeau à queue courte). Seul le dessin change : son corps compte autant dans les collisions.

## Pourquoi les résultats changent-ils ?

La carte, les positions et certaines décisions sont tirées au hasard avec `std::mt19937`.
**Avec le même programme compilé, une même graine redonne exactement la même simulation** :
c'est ce qui rend les tests reproductibles. Un autre compilateur, ou la version de débogage au
lieu de la version optimisée, peut arrondir les calculs autrement : la partie finit alors par
s'écarter. L'application choisit une nouvelle graine à chaque démarrage.
