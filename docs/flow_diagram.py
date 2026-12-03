"""Produit le schéma « qui fait quoi » : le thread principal, le thread de calcul et les workers.

Ce schéma décrit un déroulement : il est écrit à la main ci-dessous, et non lu dans le code.
Le modifier dès que la boucle principale, le thread de calcul, le partage entre workers ou les
étapes d'une génération changent. Il est produit par python docs/generate_diagrams.py.
"""
import io, os
from xml.sax.saxutils import escape

INK = "#17212b"
GREY = "#3b4a5a"
# Couleur de fond, puis couleur du trait et des noms de fonctions.
COLORS = {"main": ("#f1effd", "#534ab7"), "calc": ("#e6f6ef", "#0f6e56"),
          "shared": ("#fcefe9", "#a8461f"), "note": ("#ffffff", "#7a8896")}

# Colonnes : position et largeur des cartes.
MAIN_X, MAIN_W = 35, 370
CALC_X, CALC_W = 545, 400
WORK_X, WORK_W = 995, 365
SPAN_W = WORK_X + WORK_W - CALC_X
GAP = 26


def wrap(text, width, size):
    """Coupe un texte en lignes qui tiennent dans la largeur, d'après une largeur moyenne de lettre."""
    limit = max(10, int(width / (size * 0.53)))
    lines, line = [], ""
    for word in text.split():
        if line and len(line) + 1 + len(word) > limit:
            lines.append(line)
            line = word
        else:
            line = f"{line} {word}" if line else word
    if line:
        lines.append(line)
    return lines


class Flow:
    def __init__(self, width, title):
        self.width, self.title = width, title
        self.back, self.cards, self.arrows = [], [], []
        self.rects = {}

    def text(self, x, y, value, css, color=None, anchor="start"):
        fill = f' fill="{color}"' if color else ""
        self.cards.append(f'<text x="{x}" y="{y}" class="{css}"{fill} text-anchor="{anchor}">{escape(value)}</text>')

    def paragraphs(self, x, y, width, items, css="body", size=13, step=18):
        """Écrit des paragraphes ; ceux qui commencent par « • » sont des puces. Renvoie la hauteur."""
        top = y
        for index, item in enumerate(items):
            if index:
                y += 5
            bullet = item.startswith("• ")
            indent = 14 if bullet else 0
            for number, line in enumerate(wrap(item[2:] if bullet else item, width - indent, size)):
                if bullet and number == 0:
                    self.text(x, y + 13, "•", css)
                self.text(x + indent, y + 13, line, css)
                y += step
        return y - top

    def card(self, key, kind, x, y, w, title, code, items):
        """Une étape : son nom, la fonction du code qui la fait, puis ce qu'elle fait. Renvoie la hauteur."""
        fill, stroke = COLORS[kind]
        index = len(self.cards)
        inner = w - 24
        height = 12
        # Le gras est plus large : la coupe suppose une lettre plus grande.
        for line in wrap(title, inner, 17):
            self.text(x + 12, y + height + 15, line, "title")
            height += 20
        for line in wrap(code, inner, 12.5):
            self.text(x + 12, y + height + 14, line, "code", stroke)
            height += 17
        height += 6
        height += self.paragraphs(x + 12, y + height, inner, items) + 10
        self.cards.insert(index, f'<rect x="{x}" y="{y}" width="{w}" height="{height}" rx="6" '
                                 f'fill="{fill}" stroke="{stroke}" stroke-width="1.4"/>')
        self.rects[key] = (x, y, w, height)
        return height

    def note(self, key, x, y, w, items):
        """Une remarque en pointillés : elle explique un choix, elle n'est pas une étape."""
        index = len(self.cards)
        height = self.paragraphs(x + 12, y + 10, w - 24, items, "note", 12.5, 17) + 18
        self.cards.insert(index, f'<rect x="{x}" y="{y}" width="{w}" height="{height}" rx="6" fill="#ffffff" '
                                 f'stroke="{COLORS["note"][1]}" stroke-width="1.1" stroke-dasharray="5 4"/>')
        self.rects[key] = (x, y, w, height)
        return height

    def frame(self, x, y, w, h, label):
        """Un cadre en pointillés autour d'étapes répétées, avec sa légende en haut à droite de la flèche.

        Son fond cache les bords des colonnes qu'il traverse."""
        self.back.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="10" fill="#fafbfc" '
                         f'stroke="{GREY}" stroke-width="1.2" stroke-dasharray="7 5"/>')
        self.back.append(f'<text x="{CALC_X + CALC_W / 2 + 14}" y="{y + 19}" class="frame">{escape(label)}</text>')

    def arrow(self, points, color=GREY, label=None, at=None):
        path = "M " + " L ".join(f"{x} {y}" for x, y in points)
        marker = "arrow" if color == GREY else "arrowlink"
        self.arrows.append(f'<path d="{path}" fill="none" stroke="{color}" stroke-width="1.6" marker-end="url(#{marker})"/>')
        if label:
            self.text(at[0], at[1], label, "link", color)

    def down(self, x, top, bottom):
        self.arrow([(x, top + 2), (x, bottom - 2)])

    def save(self, path, height):
        svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.width} {height}" role="img" aria-label="{escape(self.title)}">
<title>{escape(self.title)}</title>
<style>
 text {{ font-family: "Segoe UI", Arial, sans-serif; fill: {INK}; }}
 .lane {{ font-size: 19px; font-weight: 700; }}
 .lanetext {{ font-size: 13.5px; }}
 .title {{ font-size: 15.5px; font-weight: 700; }}
 .code {{ font-size: 12.5px; font-family: Consolas, "Courier New", monospace; }}
 .body {{ font-size: 13px; }}
 .note {{ font-size: 12.5px; font-style: italic; fill: #4a5968; }}
 .frame {{ font-size: 13px; font-weight: 700; fill: {GREY}; }}
 .link {{ font-size: 12px; font-weight: 700; }}
 .legend {{ font-size: 13px; }}
</style>
<defs>
 <marker id="arrow" viewBox="0 0 12 12" refX="11" refY="6" markerWidth="12" markerHeight="12" markerUnits="userSpaceOnUse" orient="auto"><path d="M1 1 L11 6 L1 11" fill="none" stroke="{GREY}" stroke-width="1.6"/></marker>
 <marker id="arrowlink" viewBox="0 0 12 12" refX="11" refY="6" markerWidth="12" markerHeight="12" markerUnits="userSpaceOnUse" orient="auto"><path d="M1 1 L11 6 L1 11" fill="none" stroke="#b02a37" stroke-width="1.8"/></marker>
</defs>
<rect width="{self.width}" height="{height}" fill="#ffffff"/>
{"".join(self.back)}
{"".join(self.arrows)}
{"".join(self.cards)}
</svg>
'''
        io.open(path, "w", encoding="utf-8", newline="\n").write(svg)


def generate(out):
    f = Flow(1400, "Qui fait quoi : le thread principal, le thread de calcul et les workers")
    LINK = "#b02a37"

    # ------------------------------------------------------------ en-têtes des trois colonnes
    lanes = [(20, 400, "main", "Thread principal",
              "Le thread de main(), présent dès le lancement du programme. Il gère la fenêtre et "
              "l'écran ; il ne calcule jamais la simulation."),
             (520, 450, "calc", "Thread de calcul",
              "Un seul std::jthread, créé pour chaque partie (SimulationRunner). C'est le seul "
              "thread qui modifie la simulation."),
             (980, 410, "shared", "Workers",
              "Des std::jthread d'aide (WorkerPool), en deux groupes. L'un aide le thread de calcul "
              "pour la simulation, l'autre aide le thread principal pour le dessin.")]
    for x, w, kind, name, about in lanes:
        f.text(x + 15, 42, name, "lane", COLORS[kind][1])
        f.paragraphs(x + 15, 52, w - 30, [about], "lanetext", 13.5, 18)
    top = 120

    # ------------------------------------------------------------ thread principal : une image
    main = [
        ("window", "Lire la fenêtre", "Win32Window::ProcessEvents()",
         ["Lit les messages que Windows envoie à la fenêtre : touche, clic, molette, fermeture.",
          "Ils sont rangés dans des files : aucun clic n'est perdu, même quand une image est lente.",
          "Si la fenêtre est fermée, la boucle s'arrête et le programme se termine."]),
        ("input", "Comprendre les clics et les touches", "Win32Input::Read(), UiController::Handle()",
         ["Traduit un clic (un seul par image) et les touches en une action : bouton cliqué, case "
          "choisie, animal à poser, pouvoir divin à lancer, vue 2D ou 3D, courbes…"]),
        ("apply", "Appliquer l'action", "Application::Apply()",
         ["Démarre ou recommence une partie, revient à l'accueil, met en pause, change la vitesse, "
          "avance d'une seule génération.",
          "Un animal posé à la souris est confié au thread de calcul. Un pouvoir divin lance d'abord "
          "son animation : AdvanceEffects() le confie au thread au moment de l'impact. La confirmation "
          "de sortie le fige.",
          "Pendant le test des workers, pause, vitesse, ajouts et pouvoirs sont ignorés : ils "
          "fausseraient la comparaison."]),
        ("clock", "Faire avancer l'horloge", "Application::Advance(), SimulationClock",
         ["Transforme le temps écoulé depuis l'image précédente en générations dues : 1, 2, 5 ou 10 "
          "par seconde selon la vitesse. En pause, rien n'est dû.",
          "Pendant un calcul, une seule génération au plus attend : le retard ne s'accumule pas."]),
        ("dispatch", "Envoyer le travail", "Application::Dispatch()",
         ["Si le thread de calcul est libre, lui demande les n générations dues et le réveille. S'il est "
          "occupé, n'envoie rien.",
          "La fenêtre n'attend donc jamais la fin d'un calcul."]),
        ("bench", "Suivre le test des workers", "Application::FollowBenchmark()",
         ["Seulement pendant ce test : relève la durée de chaque génération. À la fin d'une partie, "
          "relance la même carte avec l'autre réglage, avec puis sans workers. À la fin, fait "
          "afficher le bilan."]),
        ("draw", "Dessiner", "Win32Renderer::DrawSimulation()",
         ["Prend la dernière photo publiée par le thread de calcul, sans attendre la suivante.",
          "Dessine la carte en 2D (fond gardé, dont seules les cases qui changent de couleur sont repeintes ; "
          "animaux dessinés par la carte graphique avec Direct2D, ou par GDI) ou en 3D (décor de ciel et "
          "de mer par BuildBackdrop(), puis polygones remplis par la carte graphique avec Direct3D 11, "
          "ou par GDI).",
          "Place chaque animal le long de son trajet selon l'avancement de l'horloge : il glisse au "
          "lieu de sauter. Ajoute les flammes et les pouvoirs animés (BuildEffects(), "
          "EffectPainter::Draw()), puis les panneaux ou les courbes.",
          "Pour les grandes cartes, il se fait aider par son propre groupe de workers, à part de celui de la "
          "simulation : construction des polygones de la 3D (SceneBuilder), formes des animaux de la 2D, "
          "écriture des sommets pour la carte graphique. Le résultat est le même qu'avec un seul thread."]),
    ]
    y = top
    for index, (key, title, code, items) in enumerate(main):
        if index:
            f.down(MAIN_X + MAIN_W / 2, y - GAP, y)
        y += f.card(key, "main", MAIN_X, y, MAIN_W, title, code, items) + GAP
    f.down(MAIN_X + MAIN_W / 2, y - GAP, y)
    f.note("again", MAIN_X, y, MAIN_W,
           ["Puis l'image suivante recommence en haut, tant que la fenêtre reste ouverte."])

    # ------------------------------------------------------------ thread de calcul et workers
    center = CALC_X + CALC_W / 2
    y = top
    last = None  # bas de la dernière étape du thread de calcul, pour la flèche suivante

    def step(key, title, code, items, beside=None, span=False):
        """Ajoute une étape du thread de calcul (ou partagée), avec à côté une carte des workers."""
        nonlocal y, last
        if last is not None:
            f.down(center, last, y)
        if span:
            height = f.card(key, "shared", CALC_X, y, SPAN_W, title, code, items)
        else:
            height = f.card(key, "calc", CALC_X, y, CALC_W, title, code, items)
        if beside:
            kind, other, text = beside
            if kind == "note":
                height = max(height, f.note(other, WORK_X, y, WORK_W, text))
            else:
                height = max(height, f.card(other, "shared", WORK_X, y, WORK_W, *text))
        last = y + f.rects[key][3]
        y += height + GAP

    def open_frame():
        """Réserve la ligne de légende d'un cadre ; renvoie son haut."""
        nonlocal y
        start = y
        y += 34
        return start

    step("wait", "Attendre", "SimulationRunner::Work()",
         ["Dort sans utiliser le processeur.",
          "Se réveille quand la fenêtre demande des générations, un animal ou un pouvoir."],
         ("card", "sleep", ("Dormir", "WorkerPool::Work()",
                            ["Attendent sans utiliser le processeur qu'un partage leur ouvre une place."])))
    step("insert", "Traiter les actions à la souris", "SimulationRunner::Intervene()",
         ["S'il y en a, dans l'ordre des clics : pose les animaux (sur une case accessible) et lance "
          "les pouvoirs divins (Simulation::Invoke()), puis publie une photo."],
         ("card", "create", ("Leur création", "WorkerPool",
                             ["Groupe de la simulation : créé une seule fois, à la première génération qui "
                              "compte plus de 64 animaux, si les workers sont activés.",
                              "Un par cœur du processeur moins deux, au moins un. Le thread de calcul "
                              "travaille avec eux.",
                              "Le groupe du dessin est créé à part, à la première image de la carte."])))

    generation = open_frame()
    step("grow", "Faire avancer le feu et repousser l'herbe", "SpreadFire(), GrowVegetation()",
         ["Après un incendie ou la foudre, le feu s'étend d'abord et les cendres vieillissent.",
          "Puis chaque case de prairie qui ne brûle pas gagne de l'herbe, selon le réglage « repousse » et, quand ils sont "
          "activés, la saison (rien en hiver) et le biome (peu au désert, le double au marais)."],
         ("card", "packets", ("Comment se fait un partage", "RunInPackets(), WorkerPool::Run()",
                              ["La liste des animaux est coupée en paquets d'au moins 64, environ 4 "
                               "par thread.",
                               "Le thread de calcul réveille des workers, puis chacun, lui compris, prend "
                               "le paquet suivant tant qu'il en reste.",
                               "Il attend que tous aient fini avant de continuer.",
                               "Avec 64 animaux ou moins, il fait tout seul."])))
    step("start", "Commencer la génération", "Animal::StartPath(), BeginGeneration()",
         ["Chaque animal repart sans couple, avec un trajet vide.",
          "L'herbivore tire au sort s'il sera sur ses gardes (son instinct). Le prédateur a de "
          "nouveau faim."])

    ticks = open_frame()
    turns = open_frame()
    step("steer", "Décider", "Animal::Steer() · partagé entre le thread de calcul et les workers",
         ["Chaque animal regarde autour de lui et choisit une direction et une allure. Il ne modifie "
          "rien : tous peuvent décider en même temps.",
          "• Herbivore : fuir les chasseurs s'il est sur ses gardes ; sinon boire s'il a soif, "
          "rejoindre un partenaire, brouter sur place si l'herbe est assez riche, sinon aller vers "
          "l'herbe.",
          "• Prédateur : boire s'il a soif, rejoindre un partenaire, flâner s'il a déjà mangé, "
          "poursuivre la proie la plus proche (en forêt, vue de moins loin), sinon chercher.",
          "Chaque décision a son propre hasard, fixé par l'animal, la génération et le petit pas."],
         span=True)
    step("advance", "Avancer", "Animal::Advance() · partagé entre le thread de calcul et les workers",
         ["Chaque animal tourne un peu vers sa direction et avance d'un dixième de sa vitesse. Il "
          "contourne ce qui bloque (eau, obstacles) et ralentit en montée, en forêt et au marais. S'il passe sur une berge, "
          "il boit. Il ne modifie que lui-même et ne fait que lire la carte."],
         span=True)
    step("act", "Ranger, puis agir", "GridHabitat::Moved(), Animal::Act()",
         ["Chaque animal est inscrit dans sa nouvelle case : ce registre permet de trouver vite ses "
          "voisins.",
          "Puis chacun agit à son tour. Le prédateur attrape la proie la plus proche à sa portée, qui "
          "meurt ; le loup en meute partage son repas avec les loups proches. L'herbivore broute au "
          "dernier petit pas."],
         ("note", "why", ["Pourquoi sur un seul thread ? Deux animaux peuvent viser la même proie ou la "
                          "même herbe : à plusieurs, le gagnant dépendrait du thread qui finit le "
                          "premier."]))
    turns_end = y - GAP + 12
    y += 12
    step("push", "Calculer les poussées (un petit pas sur trois)",
         "GridHabitat::Separate() · partagé entre le thread de calcul et les workers",
         ["Seulement après les 4e, 7e et 10e petits pas : les animaux s'arrêtent donc écartés.",
          "Pour chaque animal, calcule de combien ses voisins trop proches le repoussent. Chaque "
          "corps compte avec une zone de contact de 0,05 case, sauf entre un chasseur et ses proies. "
          "Chacun lit tout le monde, mais n'écrit que sa propre poussée."],
         span=True)
    step("couples", "Pousser, former les couples", "Animal::Push(), GridHabitat::FormCouples()",
         ["Les poussées sont appliquées dans l'ordre des cases ; les couples se forment à chaque "
          "petit pas.",
          "Chaque femelle prête et libre (adulte, reposée, assez nourrie, pas assoiffée) "
          "s'associe au mâle prêt le plus proche, à 0,6 case au plus."],
         ("note", "order", ["Tout ce qui modifie la simulation se fait dans un ordre fixe : avec ou "
                            "sans workers, une même graine donne exactement la même partie."]))
    ticks_end = y - GAP + 12
    y += 12
    step("live", "Vivre, naître, mourir", "Simulation::BurnAnimals(), SpreadPlague(), LiveAndReproduce()",
         ["• S'il y a du feu, les animaux qui sont sur une case allumée meurent d'abord.",
          "• Pendant une peste, les malades contaminent leurs voisins ; en fin de maladie, ils meurent "
          "ou guérissent.",
          "• Tous vieillissent : âge + 1, l'énergie et l'eau baissent (l'eau deux fois plus au désert).",
          "• Chaque femelle en couple dont le partenaire vit tente une portée (chance de naissance, "
          "ajustée par la saison). Les petits mélangent les gènes des parents ; les deux parents perdent 20 d'énergie, puis "
          "se reposent.",
          "• Les morts sont comptés : faim, soif ou vieillesse.",
          "• Les morts sont retirés, les petits ajoutés."])
    step("measure", "Mesurer", "SimulationStats::RecordSample(), SimulationRunner::Compute()",
         ["Compte les animaux de chaque espèce, leur énergie et leurs gènes, et note la saison, pour "
          "les courbes. Mesure la durée de la génération."])
    step("publish", "Publier une photo", "SimulationRunner::Publish()",
         ["Environ toutes les 0,05 s de calcul, copie la carte, les animaux et l'historique dans une "
          "photo, puis la publie. La fenêtre dessinera la plus récente."])
    generation_end = y - GAP + 12
    y += 12
    step("done", "Terminer la demande", "SimulationRunner::Publish()",
         ["Le calcul s'arrête après 0,25 s, même si toutes les générations demandées ne sont pas "
          "faites : la fenêtre redemandera les suivantes.",
          "Publie la dernière photo si des générations n'ont pas encore été montrées, puis se rendort "
          "jusqu'à la demande suivante."])
    calc_end = y

    # Les cadres des étapes répétées, du plus grand au plus petit.
    right = WORK_X + WORK_W
    f.frame(CALC_X - 20, generation, right - CALC_X + 40, generation_end - generation,
            "Pour chacune des n générations demandées : Simulation::Step()")
    f.frame(CALC_X - 14, ticks, right - CALC_X + 28, ticks_end - ticks,
            "10 petits pas par génération")
    f.frame(CALC_X - 8, turns, right - CALC_X + 16, turns_end - turns,
            "À chaque petit pas : d'abord les proies (cerfs, lapins), puis les chasseurs")

    # ------------------------------------------------------------ échanges entre les deux threads
    wx, wy, _, _ = f.rects["wait"]
    ax, ay, aw, ah = f.rects["apply"]
    dx, dy, dw, dh = f.rects["dispatch"]
    f.arrow([(ax + aw, ay + ah / 2), (440, ay + ah / 2), (440, wy + 24), (wx - 2, wy + 24)], LINK,
            "Add(), Invoke()", (448, wy + 18))
    f.arrow([(dx + dw, dy + dh / 2), (462, dy + dh / 2), (462, wy + 58), (wx - 2, wy + 58)], LINK,
            "Request(n)", (468, wy + 52))
    px, py, _, ph = f.rects["publish"]
    rx, ry, rw, rh = f.rects["draw"]
    f.arrow([(px, py + ph / 2), (495, py + ph / 2), (495, ry + rh / 2), (rx + rw + 2, ry + rh / 2)], LINK,
            "photo", (rx + rw + 25, ry + rh / 2 - 6))

    # ------------------------------------------------------------ fonds des colonnes et légende
    bottom = max(calc_end, f.rects["again"][1] + f.rects["again"][3] + GAP)
    for x, w, kind, _, _ in lanes:
        f.back.insert(0, f'<rect x="{x}" y="10" width="{w}" height="{bottom - 10}" rx="10" '
                         f'fill="#fafbfc" stroke="{COLORS[kind][1]}" stroke-opacity="0.35"/>')
    y = bottom + 30
    legend = [("main", "thread principal"), ("calc", "thread de calcul seul"),
              ("shared", "partagé en paquets entre le thread de calcul et les workers de la simulation")]
    x = 30
    for kind, label in legend:
        fill, stroke = COLORS[kind]
        f.cards.append(f'<rect x="{x}" y="{y - 13}" width="26" height="16" rx="3" fill="{fill}" stroke="{stroke}"/>')
        f.text(x + 36, y, label, "legend")
        x += 36 + len(label) * 7.2 + 40
    y += 32
    f.arrow([(30, y - 5), (80, y - 5)])
    f.text(92, y, "étape suivante dans le même thread", "legend")
    f.arrow([(340, y - 5), (390, y - 5)], LINK)
    f.text(402, y, "échange entre les deux threads", "legend")
    f.back.append(f'<rect x="640" y="{y - 17}" width="50" height="22" rx="5" fill="none" stroke="{GREY}" '
                  f'stroke-width="1.2" stroke-dasharray="7 5"/>')
    f.text(702, y, "étapes répétées", "legend")
    f.cards.append(f'<rect x="900" y="{y - 17}" width="50" height="22" rx="5" fill="#ffffff" '
                   f'stroke="{COLORS["note"][1]}" stroke-width="1.1" stroke-dasharray="5 4"/>')
    f.text(962, y, "remarque, pas une étape", "legend")

    os.makedirs(out, exist_ok=True)
    f.save(out + "fils_et_workers.svg", y + 25)
