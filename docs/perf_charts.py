"""Produit les graphiques de performance au format SVG, d'après docs/perf_data.json.

Les mesures sont faites avec un programme temporaire, puis reportées dans perf_data.json : ce
fichier garde aussi les conditions de mesure. Pour refaire un graphique, mettre à jour ce fichier,
puis lancer depuis la racine du projet : python docs/generate_diagrams.py
"""
import io, json, math, os
from xml.sax.saxutils import escape

INK = "#17212b"
GREY = "#3b4a5a"
LIGHT = "#d5dce3"
CORAL = "#b0472a"
TEAL = "#0f6e56"
PURPLE = "#534ab7"
AMBER = "#b7791f"
STEEL = "#6b7b8c"


def fr(value, digits=1):
    """Un nombre à la française : virgule décimale, espace pour les milliers."""
    text = f"{value:,.{digits}f}".replace(",", " ").replace(".", ",")
    return text.rstrip("0").rstrip(",") if digits and "," in text else text


class Chart:
    """Un graphique : cadre, axes, séries et textes, écrits dans un fichier SVG."""

    def __init__(self, width, height, title, subtitle, left=84, right=190, top=92, bottom=118):
        self.width, self.height, self.title, self.subtitle = width, height, title, subtitle
        self.left, self.right, self.top, self.bottom = left, right, top, bottom
        self.parts = []

    @property
    def plot_width(self):
        return self.width - self.left - self.right

    @property
    def plot_height(self):
        return self.height - self.top - self.bottom

    def add(self, markup):
        self.parts.append(markup)

    def text(self, x, y, value, css="label", anchor="start", color=None):
        fill = f' fill="{color}"' if color else ""
        self.add(f'<text x="{x:.1f}" y="{y:.1f}" class="{css}" text-anchor="{anchor}"{fill}>{escape(value)}</text>')

    def line(self, x1, y1, x2, y2, color=LIGHT, width=1.0, dash=None):
        dashed = f' stroke-dasharray="{dash}"' if dash else ""
        self.add(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" '
                 f'stroke-width="{width}"{dashed}/>')

    def polyline(self, points, color, width=2.6, dash=None):
        dashed = f' stroke-dasharray="{dash}"' if dash else ""
        path = " ".join(f"{x:.1f},{y:.1f}" for x, y in points)
        self.add(f'<polyline points="{path}" fill="none" stroke="{color}" stroke-width="{width}" '
                 f'stroke-linejoin="round"{dashed}/>')

    def dot(self, x, y, color):
        self.add(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.6" fill="#ffffff" stroke="{color}" stroke-width="2.4"/>')

    def rect(self, x, y, w, h, fill, stroke="none"):
        self.add(f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" fill="{fill}" stroke="{stroke}"/>')

    def save(self, path):
        svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {self.width} {self.height}" role="img" aria-label="{escape(self.title)}">
<title>{escape(self.title)}</title>
<style>
 text {{ font-family: "Segoe UI", Arial, sans-serif; fill: {INK}; }}
 .title {{ font-size: 20px; font-weight: 700; }}
 .subtitle {{ font-size: 13px; fill: {GREY}; }}
 .axis {{ font-size: 13px; fill: {GREY}; }}
 .label {{ font-size: 13px; }}
 .value {{ font-size: 12px; font-weight: 700; }}
 .note {{ font-size: 12px; font-style: italic; fill: {GREY}; }}
 .series {{ font-size: 14px; font-weight: 700; }}
 .legend {{ font-size: 13px; }}
</style>
<rect width="{self.width}" height="{self.height}" fill="#ffffff"/>
{"".join(self.parts)}
</svg>
'''
        io.open(path, "w", encoding="utf-8", newline="\n").write(svg)


class LogScale:
    """Un axe logarithmique : transforme une valeur en position sur l'écran."""

    def __init__(self, low, high, start, end):
        self.low, self.high, self.start, self.end = low, high, start, end

    def __call__(self, value):
        ratio = (math.log10(value) - math.log10(self.low)) / (math.log10(self.high) - math.log10(self.low))
        return self.start + ratio * (self.end - self.start)


def log_frame(chart, xs, ys, x_ticks, y_ticks, x_title, y_title):
    """Dessine la grille, les graduations et les titres d'axes d'un graphique à deux axes logarithmiques."""
    left, right = chart.left, chart.width - chart.right
    top, bottom = chart.top, chart.height - chart.bottom
    for value, text in y_ticks:
        y = ys(value)
        chart.line(left, y, right, y, LIGHT if text else "#eef1f4")
        if text:
            chart.text(left - 10, y + 4, text, "axis", "end")
    for value, text, below in x_ticks:
        x = xs(value)
        chart.line(x, top, x, bottom, "#eef1f4")
        chart.text(x, bottom + 22, text, "axis", "middle")
        chart.text(x, bottom + 40, below, "axis", "middle")
    chart.line(left, bottom, right, bottom, GREY, 1.4)
    chart.line(left, top, left, bottom, GREY, 1.4)
    chart.text((left + right) / 2, bottom + 74, x_title, "label", "middle")
    chart.add(f'<text transform="translate(22 {(top + bottom) / 2:.1f}) rotate(-90)" class="label" '
              f'text-anchor="middle">{escape(y_title)}</text>')


def conditions_line(data):
    c = data["conditions"]
    return f'{c["processor"]} · {c["build"]} · {c["image"]}'


def render_chart(data, out):
    rows = data["render3d"]
    chart = Chart(1100, 640, "Durée d'une image 3D selon la taille de la carte",
                  conditions_line(data) + " · échelles logarithmiques")
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    cells = [r["width"] * r["height"] for r in rows]
    xs = LogScale(cells[0] * 0.8, cells[-1] * 1.25, chart.left + 20, chart.width - chart.right - 20)
    ys = LogScale(1.0, 2500.0, chart.height - chart.bottom, chart.top)
    y_ticks = [(v, str(v) if v in (1, 10, 100, 1000) else "") for v in (1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000)]
    x_ticks = [(c, f'{r["width"]}×{r["height"]}', fr(c, 0)) for c, r in zip(cells, rows)]
    log_frame(chart, xs, ys, x_ticks, y_ticks, "Taille de la carte (nombre de cases en dessous)", "Durée d'une image (ms)")
    for value, label in ((1000 / 60, "60 images par seconde"), (1000 / 30, "30 images par seconde")):
        chart.line(chart.left, ys(value), chart.width - chart.right, ys(value), STEEL, 1.3, "6 5")
        chart.text(chart.left + 8, ys(value) - 6, label, "note")
    series = [("3D avec GDI", "gdi_ms", CORAL, None), ("3D avec Direct3D", "d3d_ms", TEAL, None),
              ("2D avec GDI", "flat2d_ms", PURPLE, "7 5")]
    for name, key, color, dash in series:
        points = [(xs(c), ys(r[key])) for c, r in zip(cells, rows)]
        chart.polyline(points, color, 2.6, dash)
        for (x, y), r in zip(points, rows):
            chart.dot(x, y, color)
        x, y = points[-1]
        chart.text(chart.width - chart.right + 12, y + 5, name, "series", color=color)
        chart.text(chart.width - chart.right + 12, y + 22, f'{fr(rows[-1][key])} ms', "value", color=color)
    # Les valeurs de la 3D, au-dessus de GDI et au-dessous de Direct3D.
    for c, r in list(zip(cells, rows))[:-1]:
        chart.text(xs(c), ys(r["gdi_ms"]) - 12, fr(r["gdi_ms"]), "value", "middle", CORAL)
        chart.text(xs(c), ys(r["d3d_ms"]) + 24, fr(r["d3d_ms"]), "value", "middle", TEAL)
    gain = [r["gdi_ms"] / r["d3d_ms"] for r in rows]
    chart.text(chart.left, chart.height - 14,
               f"Gain de Direct3D sur GDI : de ×{fr(min(gain))} (petite carte) à ×{fr(max(gain))} (grande carte).",
               "note")
    chart.save(out + "perf_3d.svg")


def verdict(rows, ratio=1.10):
    """Compare la carte dédiée au processeur graphique intégré : deux lignes de texte."""
    faster, slower = [], []
    for r in rows:
        quotient = r["d3d_ms"] / r["nvidia_ms"]
        label = f'{r["width"]}×{r["height"]}'
        if quotient > ratio:
            faster.append(label)
        elif quotient < 1 / ratio:
            slower.append(label)
    first = "Carte dédiée plus rapide à : " + (", ".join(faster) if faster else "aucune taille") + "."
    second = "Plus lente à : " + (", ".join(slower) if slower else "aucune taille") + " ; équivalente ailleurs (à 10 % près)."
    return first, second


def comparison_chart(data, out, rows_key, name, api, highest):
    """Trois barres par taille de carte : GDI, puis l'interface de la carte graphique (api) sur le processeur graphique intégré et sur la carte dédiée."""
    rows = data[rows_key]
    title = f"{name} : GDI, {api} sur le processeur graphique intégré, {api} sur la carte dédiée"
    chart = Chart(1100, 660, title, conditions_line(data) + " · échelle logarithmique", right=50, bottom=150)
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    series = [(f"{name} avec GDI (processeur)", "gdi_ms", CORAL),
              (f"{name} avec {api}, processeur graphique intégré Intel", "d3d_ms", TEAL),
              (f"{name} avec {api}, carte dédiée NVIDIA", "nvidia_ms", AMBER)]
    left, right = chart.left, chart.width - chart.right
    top, bottom = chart.top, chart.height - chart.bottom
    ys = LogScale(1.0, highest, bottom, top)
    for value in (1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000):
        if value > highest:
            continue
        chart.line(left, ys(value), right, ys(value), LIGHT if value in (1, 10, 100, 1000) else "#eef1f4")
        if value in (1, 10, 100, 1000):
            chart.text(left - 10, ys(value) + 4, str(value), "axis", "end")
    for value, label in ((1000 / 60, "60 images par seconde"), (1000 / 30, "30 images par seconde")):
        chart.line(left, ys(value), right, ys(value), STEEL, 1.3, "6 5")
        chart.text(left + 8, ys(value) - 6, label, "note")
    chart.line(left, bottom, right, bottom, GREY, 1.4)
    chart.add(f'<text transform="translate(22 {(top + bottom) / 2:.1f}) rotate(-90)" class="label" '
              f'text-anchor="middle">Durée d&apos;une image (ms)</text>')
    slot = (right - left) / len(rows)
    bar = slot * 0.24
    for index, r in enumerate(rows):
        group = left + slot * index + (slot - bar * len(series) - 6 * (len(series) - 1)) / 2
        for number, (_, key, color) in enumerate(series):
            x = group + number * (bar + 6)
            y = ys(r[key])
            chart.rect(x, y, bar, bottom - y, color)
            chart.text(x + bar / 2, y - 6, fr(r[key]), "value", "middle", color)
        chart.text(left + slot * (index + 0.5), bottom + 22, f'{r["width"]}×{r["height"]}', "axis", "middle")
        chart.text(left + slot * (index + 0.5), bottom + 40, fr(r["width"] * r["height"], 0) + " cases", "axis", "middle")
    for index, (label, _, color) in enumerate(series):
        y = bottom + 76 + index * 20
        chart.rect(left, y - 11, 16, 14, color)
        chart.text(left + 26, y, label, "legend")
    big = rows[-1]
    chart.text(left + 560, bottom + 76,
               f'À {big["width"]}×{big["height"]} : {api} intégré ×{fr(big["gdi_ms"] / big["d3d_ms"])} '
               f'et carte dédiée ×{fr(big["gdi_ms"] / big["nvidia_ms"])} plus rapides que GDI.', "note")
    first, second = verdict(rows)
    chart.text(left + 560, bottom + 96, first, "note")
    chart.text(left + 560, bottom + 116, second, "note")
    chart.save(out + name_to_file(rows_key))


def name_to_file(rows_key):
    """Nom du fichier du graphique de comparaison d'une série de mesures."""
    return {"render3d": "perf_3d_comparaison.svg", "render2d": "perf_2d_comparaison.svg"}[rows_key]


def breakdown_chart(data, out):
    rows = data["render3d"]
    chart = Chart(1100, 640, "Où passe le temps d'une image 3D avec Direct3D",
                  conditions_line(data) + " · parts de la durée totale", right=60, bottom=150)
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    parts = [("Construction de la scène (processeur)", "scene_ms", PURPLE),
             ("Écriture des sommets pour la carte graphique", "fill_ms", AMBER),
             ("Dessin par la carte graphique", "draw_ms", TEAL),
             ("Copie dans l'image de la fenêtre", "copy_ms", STEEL)]
    left, right = chart.left, chart.width - chart.right
    top, bottom = chart.top, chart.height - chart.bottom
    for percent in range(0, 101, 20):
        y = bottom - (bottom - top) * percent / 100
        chart.line(left, y, right, y, LIGHT)
        chart.text(left - 10, y + 4, f"{percent} %", "axis", "end")
    chart.line(left, bottom, right, bottom, GREY, 1.4)
    slot = (right - left) / len(rows)
    bar = slot * 0.56
    for index, r in enumerate(rows):
        x = left + slot * index + (slot - bar) / 2
        total = sum(r[key] for _, key, _ in parts)
        y = bottom
        for _, key, color in parts:
            share = r[key] / total
            height = (bottom - top) * share
            y -= height
            chart.rect(x, y, bar, height, color, "#ffffff")
            if share >= 0.045:
                chart.text(x + bar / 2, y + height / 2 + 4, f"{fr(100 * share, 0)} %", "value", "middle", "#ffffff")
        chart.text(x + bar / 2, top - 10, f'{fr(r["d3d_ms"])} ms', "value", "middle")
        chart.text(x + bar / 2, bottom + 22, f'{r["width"]}×{r["height"]}', "axis", "middle")
        chart.text(x + bar / 2, bottom + 40, f'{fr(r["faces"], 0)} polygones', "axis", "middle")
    for index, (name, _, color) in enumerate(parts):
        y = bottom + 74 + index * 20
        chart.rect(left, y - 11, 16, 14, color)
        chart.text(left + 26, y, name, "legend")
    chart.text(left + 470, bottom + 74, "Au-dessus des barres : durée totale de l'image.", "note")
    chart.save(out + "perf_3d_repartition.svg")


def parallel_chart(data, out):
    """Deux barres par taille de carte : l'image 3D à un seul thread, puis avec les workers et les tampons gardés."""
    info = data["render3d_parallel"]
    rows = info["rows"]
    chart = Chart(1100, 660, "Image 3D avec Direct3D : un seul thread, puis les workers",
                  conditions_line(data) + f' · {info["workers"]} workers · échelle logarithmique', right=50, bottom=150)
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    series = [("Un seul thread, mémoire réservée à chaque image", "frame_single_ms", CORAL),
              (f'{info["workers"]} workers, tampons gardés d\'une image à l\'autre (l\'application)', "frame_workers_ms", TEAL)]
    left, right = chart.left, chart.width - chart.right
    top, bottom = chart.top, chart.height - chart.bottom
    ys = LogScale(1.0, 300.0, bottom, top)
    for value in (1, 2, 5, 10, 20, 50, 100, 200):
        chart.line(left, ys(value), right, ys(value), LIGHT if value in (1, 10, 100) else "#eef1f4")
        if value in (1, 10, 100):
            chart.text(left - 10, ys(value) + 4, str(value), "axis", "end")
    for value, label in ((1000 / 60, "60 images par seconde"), (1000 / 30, "30 images par seconde")):
        chart.line(left, ys(value), right, ys(value), STEEL, 1.3, "6 5")
        chart.text(left + 8, ys(value) - 6, label, "note")
    chart.line(left, bottom, right, bottom, GREY, 1.4)
    chart.add(f'<text transform="translate(22 {(top + bottom) / 2:.1f}) rotate(-90)" class="label" '
              f'text-anchor="middle">Durée d&apos;une image (ms)</text>')
    slot = (right - left) / len(rows)
    bar = slot * 0.32
    for index, r in enumerate(rows):
        group = left + slot * index + (slot - bar * len(series) - 6 * (len(series) - 1)) / 2
        for number, (_, key, color) in enumerate(series):
            x = group + number * (bar + 6)
            y = ys(r[key])
            chart.rect(x, y, bar, bottom - y, color)
            chart.text(x + bar / 2, y - 6, fr(r[key]), "value", "middle", color)
        chart.text(left + slot * (index + 0.5), bottom + 22, f'{r["width"]}×{r["height"]}', "axis", "middle")
        chart.text(left + slot * (index + 0.5), bottom + 40, fr(r["animals"], 0) + " animaux", "axis", "middle")
    for index, (label, _, color) in enumerate(series):
        y = bottom + 76 + index * 20
        chart.rect(left, y - 11, 16, 14, color)
        chart.text(left + 26, y, label, "legend")
    big = rows[-1]
    chart.text(left + 560, bottom + 76,
               f'À {big["width"]}×{big["height"]} : ×{fr(big["frame_single_ms"] / big["frame_workers_ms"])} plus rapide.', "note")
    gain = [r["frame_single_ms"] / r["frame_workers_ms"] for r in rows]
    chart.text(left + 560, bottom + 96, f"De ×{fr(min(gain))} (petite carte) à ×{fr(max(gain))} (grande carte).", "note")
    chart.text(left + 560, bottom + 116, "L'image obtenue est identique pixel pour pixel.", "note")
    chart.save(out + "perf_3d_parallele.svg")


def scaling_chart(data, out):
    """Durée de la construction de la scène selon le nombre de workers : le gain cesse de croître avant la fin."""
    info = data["render3d_parallel"]
    scaling = info["scaling"]
    chart = Chart(1100, 600, "Construction de la scène 3D selon le nombre de workers",
                  conditions_line(data) + " · échelle logarithmique", right=190, bottom=110)
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    counts = sorted(int(w) for w in next(iter(scaling.values())))
    left, right = chart.left, chart.width - chart.right
    top, bottom = chart.top, chart.height - chart.bottom
    ys = LogScale(2.0, 200.0, bottom, top)
    xs = lambda number: left + 40 + number * (right - left - 80) / (len(counts) - 1)
    for value in (2, 5, 10, 20, 50, 100, 200):
        chart.line(left, ys(value), right, ys(value), LIGHT if value in (10, 100) else "#eef1f4")
        chart.text(left - 10, ys(value) + 4, str(value), "axis", "end")
    for number, count in enumerate(counts):
        chart.line(xs(number), top, xs(number), bottom, "#eef1f4")
        chart.text(xs(number), bottom + 22, str(count), "axis", "middle")
    chart.line(left, bottom, right, bottom, GREY, 1.4)
    chart.line(left, top, left, bottom, GREY, 1.4)
    chart.text((left + right) / 2, bottom + 50, "Workers, en plus du thread appelant (0 : un seul thread)", "label", "middle")
    chart.add(f'<text transform="translate(22 {(top + bottom) / 2:.1f}) rotate(-90)" class="label" '
              f'text-anchor="middle">Durée de BuildScene (ms)</text>')
    for (size, values), color in zip(scaling.items(), (TEAL, CORAL)):
        points = [(xs(number), ys(values[str(count)])) for number, count in enumerate(counts)]
        chart.polyline(points, color)
        for (x, y), count in zip(points, counts):
            chart.dot(x, y, color)
            chart.text(x, y - 12, fr(values[str(count)]), "value", "middle", color)
        x, y = points[-1]
        width, height = size.split("x")
        chart.text(right + 12, y + 5, f"Carte {width}×{height}", "series", color=color)
        chart.text(right + 12, y + 22, f"×{fr(values['0'] / values[str(counts[-1])])} avec {counts[-1]}", "value", color=color)
    chart.text(left, chart.height - 14,
               "Mémoire réservée à chaque image. Le gain cesse de croître vers 7 à 11 workers : ce qui reste (tri, réunion des listes, mémoire) ne se partage pas.",
               "note")
    chart.save(out + "perf_3d_workers.svg")


def generation_chart(data, out):
    info = data["generation"]
    rows = info["rows"]
    chart = Chart(1100, 640, "Durée d'une génération, sans et avec les workers",
                  f'{data["conditions"]["processor"]} · {data["conditions"]["build"]} · '
                  f'{info["workers"]} workers · échelles logarithmiques')
    chart.text(30, 40, chart.title, "title")
    chart.text(30, 62, chart.subtitle, "subtitle")
    animals = [r["animals"] for r in rows]
    xs = LogScale(animals[0] * 0.8, animals[-1] * 1.25, chart.left + 20, chart.width - chart.right - 20)
    ys = LogScale(1.0, 2000.0, chart.height - chart.bottom, chart.top)
    y_ticks = [(v, str(v) if v in (1, 10, 100, 1000) else "") for v in (1, 2, 5, 10, 20, 50, 100, 200, 500, 1000)]
    x_ticks = [(r["animals"], fr(r["animals"], 0), f'{r["width"]}×{r["height"]}') for r in rows]
    log_frame(chart, xs, ys, x_ticks, y_ticks, "Animaux vivants (taille de la carte en dessous)",
              "Durée d'une génération (ms)")
    for value, label in ((100, "Vitesse ×10 : 100 ms par génération"), (1000, "Vitesse ×1 : 1 000 ms par génération")):
        chart.line(chart.left, ys(value), chart.width - chart.right, ys(value), STEEL, 1.3, "6 5")
        chart.text(chart.left + 8, ys(value) - 6, label, "note")
    for name, key, color in (("Sans workers", "without_workers_ms", CORAL), ("Avec workers", "with_workers_ms", TEAL)):
        points = [(xs(r["animals"]), ys(r[key])) for r in rows]
        chart.polyline(points, color)
        for x, y in points:
            chart.dot(x, y, color)
        x, y = points[-1]
        chart.text(chart.width - chart.right + 12, y + 5, name, "series", color=color)
        chart.text(chart.width - chart.right + 12, y + 22, f'{fr(rows[-1][key])} ms', "value", color=color)
    for r in rows[:-1]:
        chart.text(xs(r["animals"]), ys(r["without_workers_ms"]) - 12, fr(r["without_workers_ms"]), "value", "middle", CORAL)
        chart.text(xs(r["animals"]), ys(r["with_workers_ms"]) + 24, fr(r["with_workers_ms"]), "value", "middle", TEAL)
    gain = [r["without_workers_ms"] / r["with_workers_ms"] for r in rows]
    chart.text(chart.left, chart.height - 14,
               f"Gain des workers : de ×{fr(min(gain))} (peu d'animaux) à ×{fr(max(gain))} (beaucoup d'animaux).",
               "note")
    chart.save(out + "perf_generation.svg")


def generate(out):
    """Écrit les graphiques dans le dossier out (avec une barre oblique finale)."""
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "perf_data.json")
    with io.open(path, encoding="utf-8") as source:
        data = json.load(source)
    os.makedirs(out, exist_ok=True)
    render_chart(data, out)
    comparison_chart(data, out, "render3d", "3D", "Direct3D", 2500.0)
    comparison_chart(data, out, "render2d", "2D", "Direct2D", 120.0)
    breakdown_chart(data, out)
    parallel_chart(data, out)
    scaling_chart(data, out)
    generation_chart(data, out)
