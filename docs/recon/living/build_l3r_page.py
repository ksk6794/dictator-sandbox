"""The page of the rest of L3 (decisions 164 to 169): six films of two halves, the files as they are on the left (L3's switches at 0),
the palms on the right, each with where to look and one question. The videos are embedded as data URIs.

python -I docs/recon/living/build_l3r_page.py   -> Saved/Recon/living/l3r/page/l3_palms.html
(after make_l3r_films.py and make_pairs.py ... join)
"""
import base64
import html
import os

PAIRS = os.path.join('Saved', 'Recon', 'living', 'l3r', 'pairs')
OUT = os.path.join('Saved', 'Recon', 'living', 'l3r', 'page')
os.makedirs(OUT, exist_ok=True)

# pair, title, left, right, where to look
FILMS = [
    ('l3r_nape', 'Удар в затылок сзади, 20 Н·с',
     'Рук нет: ладонь на затылке выключена с вашего «нет» (вы видели, как ладонь висит в стороне от затылка и задевает голову по пути).',
     'Левая рука поднимается сбоку, локоть в сторону и чуть назад, ладонь обхватывает затылок и лежит на нём 1,8 с из 2,5, прижимаясь с силой до 22 Н. Предплечье голову не задевает.',
     'На кисть на затылке с 4.0 с.'),
    ('l3r_thigh', 'Лежащего бьют в левое бедро, 60 Н·с',
     'Тело подтягивает колени, руки подняты перед грудью и бедра не касаются.',
     'Левая ладонь ложится на бедро и лежит на нём около секунды из 2,3 (раньше 0,2 с): предплечье вдоль бедра.',
     'На левую руку у согнутого бедра.'),
    ('l3r_head_cover', 'Лежащего на спине бьют в голову, 15 Н·с',
     'Укрытие головы: руки у головы, предплечья перед лицом.',
     'Обе ладони вместе на затылке (голова лежит на них), локти подняты и сведены перед лицом, 45 см между локтями (плечи 44 см). За 0,75 с до конца укрытия ладони отпускаются.',
     'На локти перед лицом и кисти за головой.'),
    ('l3r_face_belly', 'Удар в лицо, через 1,2 с удар в живот',
     'Рука к лицу, потом тело сгибается (вы назвали это естественным).',
     'Ладонь на лице, второй удар снимает её, и обе ладони идут на живот. Ноги: четыре шага, как без ладоней, ни один не заходит за другую ногу (вы видели скрещённые ноги).',
     'На ноги после второго удара.'),
    ('l3r_kick_belly', 'Лежащего бьют ногой в живот сбоку',
     'Укрытие туловища: колени подтянуты, руки перед грудью. Нога бьёт до поверхности тела, как бьёт человек, и тело сдвигается на 20 см (в пробах 29 ноября его отбрасывало на метр).',
     'Над тем же укрытием левая ладонь ложится на живот и держится на нём 1,8 с; правая рука под телом не дотягивается.',
     'На левую кисть после удара.'),
    ('l3r_knock_kick', 'Нокдаун ударом ноги в голову',
     'Тело падает на спину, руки остаются раскинутыми, потом встаёт.',
     'Через 0,3 с после падения обе ладони идут к лицу и лежат на нём 1,9 с, потом подъём. Раньше руки лежащего тянулись к лицу 2 секунды и не доходили.',
     'На то, как быстро руки приходят к лицу.'),
]

cards = []
for index, (name, title, left, right, look) in enumerate(FILMS, 1):
    with open(os.path.join(PAIRS, name + '.mp4'), 'rb') as f:
        data = base64.b64encode(f.read()).decode('ascii')
    cards.append(f'''
<section class="film" id="film-{index}">
  <h2><span class="num">{index}</span>{html.escape(title)}</h2>
  <video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
  <div class="halves">
    <div><span class="tag">СЕЙЧАС</span><p>{html.escape(left)}</p></div>
    <div><span class="tag tag-b">ПРОБА</span><p>{html.escape(right)}</p></div>
  </div>
  <p class="look">Куда смотреть: {html.escape(look)}</p>
  <p class="ask">Правая половина годится?</p>
</section>''')

page = f'''<title>Ладони на месте</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* One column of films, each a card with its two halves described under it. */
:root {{
  --bg: #f3f4f1; --fg: #1d211c; --muted: #5d665a; --card: #ffffff; --line: #d9ddd4; --accent: #4b5320; --accent-2: #8a5a14;
  --display: "Space Grotesk", system-ui, sans-serif; --text: "Inter", system-ui, sans-serif;
}}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{
  --bg: #161814; --fg: #e8ebe3; --muted: #a3ab9c; --card: #20231d; --line: #343a30; --accent: #a9b86a; --accent-2: #e0a95a; color-scheme: dark }} }}
:root[data-theme="dark"] {{ --bg: #161814; --fg: #e8ebe3; --muted: #a3ab9c; --card: #20231d; --line: #343a30; --accent: #a9b86a; --accent-2: #e0a95a; color-scheme: dark }}
body {{ background: var(--bg); color: var(--fg); font-family: var(--text); line-height: 1.5;
  padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); padding-block: 24px 48px; }}
main {{ max-width: 820px; margin: 0 auto; display: grid; gap: 28px; }}
h1 {{ font-family: var(--display); font-size: 1.7rem; margin: 0; text-wrap: balance; }}
.lead {{ color: var(--muted); margin: 6px 0 0; max-width: 65ch; }}
.film {{ background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px; display: grid; gap: 12px; min-width: 0; }}
.film h2 {{ font-family: var(--display); font-size: 1.15rem; margin: 0; display: flex; gap: 10px; align-items: baseline; text-wrap: balance; }}
.num {{ color: var(--accent); font-variant-numeric: tabular-nums; }}
video {{ width: 100%; max-width: 100%; border-radius: 6px; background: #000; }}
.halves {{ display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }}
.halves p {{ margin: 4px 0 0; }}
.tag {{ font-size: 0.75rem; letter-spacing: 0.08em; font-weight: 600; color: var(--muted); }}
.tag-b {{ color: var(--accent-2); }}
.look {{ margin: 0; color: var(--muted); }}
.ask {{ margin: 0; font-weight: 600; font-size: 1.05rem; }}
@media (max-width: 560px) {{ .halves {{ grid-template-columns: 1fr; }} }}
</style>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;600&family=Space+Grotesk:wght@500;600&display=swap">
<main>
  <header>
    <h1>Ладони на ударенном месте</h1>
    <p class="lead">Остаток L3 на новом теле, 30 ноября. В каждой ленте слева тело как сейчас, справа ладони включены. Слева в кадре написано СЕЙЧАС, справа ПРОБА. Под каждой лентой один вопрос.</p>
  </header>
  {''.join(cards)}
</main>
'''
target = os.path.join(OUT, 'l3_palms.html')
with open(target, 'w', encoding='utf-8') as f:
    f.write(page)
print(target, round(os.path.getsize(target) / 1024), 'KB')
