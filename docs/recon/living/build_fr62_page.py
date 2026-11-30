"""The page of FR-62 (decisions 141, 171): four films of two halves, the files on the left (fall_hurt 0), the pain shown on the right,
each with where to look and one question. The videos are embedded as data URIs.

python -I docs/recon/living/build_fr62_page.py   -> Saved/Recon/living/fr62/page/fr62_pain.html
"""
import base64
import html
import os

PAIRS = os.path.join('Saved', 'Recon', 'living', 'fr62', 'pairs')
OUT = os.path.join('Saved', 'Recon', 'living', 'fr62', 'page')
os.makedirs(OUT, exist_ok=True)

FILMS = [
    ('fr62_wall_back', 'Падение назад у стены, 160 Н·с',
     'Тело оседает у стены сидя, голова опущена, руки на коленях, и через полторы секунды встаёт (вы сказали: «пауза; надо показать, что больно»).',
     'Голова ударилась о стену затылком; сидя, лицо смотрит вниз, поэтому правая ладонь ложится на свободную сторону головы и держится там, пока тело сидит.',
     'На правую руку у головы, с 4 с.'),
    ('fr62_wall_forward', 'Падение вперёд у стены, 200 Н·с',
     'Тело бьётся лицом о стену, отваливается на спину и встаёт (вы просили: «взяться за лицо руками, показать боль»).',
     'Лицо ударилось о стену, поэтому ладонь идёт не на лицо, а на доступную сторону головы, и держится там 2,5 с; затем подъём.',
     'На левую руку у головы, когда тело лежит.'),
    ('fr62_wall_side', 'Падение вбок у стены, 200 Н·с',
     'Тело падает на бок у стены и встаёт.',
     'Голова ударилась боком; левая ладонь ложится на свободную сторону головы и держится 2,5 с.',
     'На левую руку у головы.'),
    ('fr62_open_back', 'Падение на спину в открытом месте, 300 Н·с',
     'Тело падает на спину, ударяется затылком об пол, лежит и встаёт.',
     'Обе ладони ложатся на лицо, как после нокдауна, на 2,5 с; затем подъём.',
     'На руки у лица.'),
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

page = f'''<title>Боль после падения</title>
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
    <h1>Боль после сильного падения</h1>
    <p class="lead">FR-62, 30 ноября. Когда голова сильно ударяется о стену или пол, тело берётся рукой за ту сторону головы, до которой может дотянуться: не за лицо, если оно у стены или смотрит в пол. Слева тело как сейчас, справа проба. Под каждой лентой один вопрос.</p>
  </header>
  {''.join(cards)}
</main>
'''
target = os.path.join(OUT, 'fr62_pain.html')
with open(target, 'w', encoding='utf-8') as f:
    f.write(page)
print(target, round(os.path.getsize(target) / 1024), 'KB')
