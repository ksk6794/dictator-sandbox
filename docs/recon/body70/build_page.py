# The page of FR-66's films for the owner (docs/recon/body70_plan.md, step 6): nine films of two halves, today's body on the
# left (NOW) and the new one on the right (TRIAL), what each half did as its run says, where to look, one question a film.
#   python -I docs\recon\body70\build_page.py      -> Saved\Recon\body70\page\new_body.html
# (make_films70.py, make_pairs.py, film.ps1 -Films and make_pairs.py ... join first.)
import base64
import html
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
MP4 = os.path.join(REPO, 'Saved', 'Recon', 'body70', 'films', 'mp4')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'body70', 'page')
os.makedirs(OUT, exist_ok=True)

# film, title, today's body, the new one, where to look, the question
FILMS = [
    ('f1_breath_back', 'Дыхание лёжа на спине (L1)',
     'Сбит ударом 200 Н·с, лежит на спине. Дыхание видно по плечам и правой кисти; пауз дольше секунды нет.',
     'Лежит так же. Дыхание видно по плечам слабее: подъём плеча 0,6–0,9 см против 0,8; есть паузы 1,2–2 с (порог набора — 1 с). Угол ключиц в позе дыхания пересчитан по их длине (8° → 8,9°).',
     'На плечи и грудь с 2-й секунды ленты.',
     'Дыхание на спине у нового тела видно — годится?'),
    ('f2_breath_chest', 'Дыхание лёжа на груди (L1)',
     'Сбит ударом в спину, лежит на груди. Поднимается середина спины.',
     'Лежит на груди так же; пауз дольше секунды нет.',
     'На середину спины.',
     'Годится?'),
    ('f3_chest_30', 'Шаг от 30 Н·с в грудь (L2)',
     'Шаг назад, вторая нога приставляется; тело остаётся в 26 см позади.',
     'То же: шаг назад, приставление, тело в 22 см позади, встало за 1,29 с.',
     'На ноги с 0,3 по 1,6 с ленты.',
     'Годится?'),
    ('f4_chest_80', 'Шаг от 80 Н·с в грудь (L2)',
     'Два шага, тело остаётся в 45 см позади.',
     'Два шага, тело остаётся в 43 см позади, встало за 1,41 с.',
     'На то, сколько шагов и где тело стоит в конце.',
     'Годится?'),
    ('f5_back_40', 'Толчок в спину 40 Н·с, ловля ногами (L2, решение 148)',
     'Шаг вперёд, ноги ловят тело; в 20 см впереди, встало за 0,9 с.',
     'Шаг вперёд и ловля; в 17 см впереди, встало за 1,42 с — ловит медленнее.',
     'На ноги: как быстро вторая нога ловит.',
     'Годится?'),
    ('f6_two_blows', 'Два удара в грудь по 30 Н·с через 0,4 с (L2, решение 149)',
     'Оба удара видны, три шага; тело в 35 см позади.',
     'Оба удара видны, два шага; тело в 27 см позади.',
     'На второй удар и шаг после него.',
     'Годится?'),
    ('f7_thigh_60', 'Удар в бедро спереди 60 Н·с (L2)',
     'Шаг и приставление; тело в 25 см позади.',
     'То же; тело в 21 см позади.',
     'На ударенную ногу.',
     'Годится?'),
    ('f8_knockdown', 'Нокдаун: 200 Н·с в грудь',
     'Падает на спину, лёг через 0,96 с после удара.',
     'Падает так же, лёг через 0,96 с.',
     'На падение и на то, как тело ложится.',
     'Годится?'),
    ('f9_getup', 'Подъём со спины',
     'Сбит, лежит, подъём начат на 5,59 с, стоит на 8,79 с.',
     'Подъём начат на 5,44 с, стоит на 8,64 с — так же, по той же записи.',
     'На начало подъёма и выпрямление.',
     'Годится?'),
]

cards = []
for index, (film, title, now, trial, look, question) in enumerate(FILMS, 1):
    data = base64.b64encode(open(os.path.join(MP4, film + '.mp4'), 'rb').read()).decode('ascii')
    cards.append('''<section class="film" id="f{n}">
  <h2><span class="num">{n}</span>{title}</h2>
  <video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
  <dl>
    <div><dt>Сейчас</dt><dd>{now}</dd></div>
    <div><dt>Проба</dt><dd>{trial}</dd></div>
    <div><dt>Куда смотреть</dt><dd>{look}</dd></div>
  </dl>
  <p class="q">{question} <span class="answer">да / нет</span></p>
</section>'''.format(n=index, title=html.escape(title), data=data, now=html.escape(now), trial=html.escape(trial),
                     look=html.escape(look), question=html.escape(question)))

page = '''<title>Новое тело NPC</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;600&family=IBM+Plex+Mono:wght@500&display=swap">
<style>
/* One column of films, the question under each: read and answered one by one. */
:root { --bg: #f5f6f7; --panel: #ffffff; --fg: #1d2226; --muted: #5d6870; --line: #d9dee2; --accent: #2f6f8f;
  --font: 'IBM Plex Sans', 'Segoe UI', system-ui, sans-serif; --mono: 'IBM Plex Mono', ui-monospace, Consolas, monospace; }
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) { --bg: #14181b; --panel: #1c2226; --fg: #e4e8ea; --muted: #9aa6ad; --line: #2e373c; --accent: #7fb6d1; color-scheme: dark } }
:root[data-theme="dark"] { --bg: #14181b; --panel: #1c2226; --fg: #e4e8ea; --muted: #9aa6ad; --line: #2e373c; --accent: #7fb6d1; color-scheme: dark }
body { background: var(--bg); color: var(--fg); font: 16px/1.55 var(--font); }
main { max-width: 860px; margin: 0 auto; padding-block: 28px 56px; padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); display: grid; gap: 28px; }
header h1 { font-size: 1.7rem; margin: 0 0 8px; text-wrap: balance; }
header p { margin: 0 0 6px; color: var(--muted); max-width: 68ch; }
.figs { font-family: var(--mono); font-size: .85rem; overflow-x: auto; }
.figs table { border-collapse: collapse; font-variant-numeric: tabular-nums; }
.figs td, .figs th { padding: 3px 12px 3px 0; text-align: left; border-bottom: 1px solid var(--line); white-space: nowrap; }
.film { background: var(--panel); border: 1px solid var(--line); border-radius: 6px; padding: 18px; display: grid; gap: 12px; min-width: 0; }
.film h2 { font-size: 1.15rem; margin: 0; display: flex; gap: 10px; align-items: baseline; text-wrap: balance; }
.num { font-family: var(--mono); color: var(--accent); }
video { width: 100%; max-width: 100%; border-radius: 4px; background: #000; }
dl { margin: 0; display: grid; gap: 6px; }
dl div { display: grid; grid-template-columns: 9.5rem 1fr; gap: 10px; }
dt { color: var(--muted); font-size: .8rem; text-transform: uppercase; letter-spacing: .04em; padding-top: 3px; }
dd { margin: 0; min-width: 0; }
.q { margin: 0; font-weight: 600; }
.answer { font-family: var(--mono); font-weight: 500; color: var(--accent); margin-left: 8px; }
@media (max-width: 560px) { dl div { grid-template-columns: 1fr; gap: 0; } }
</style>
<main>
<header>
  <h1>Новое тело: мужчина около 70 лет</h1>
  <p>Слева — нынешнее тело (СЕЙЧАС), справа — новое (ПРОБА): тот же удар, та же камера, то же время. Новое тело собрано из пресета MetaHuman «Walter» с заданными размерами; его физика и настройки, зависящие от длин тела, пересчитаны. Движения пожилого человека (сила, скорость, сутулость) — отдельное требование, потом.</p>
  <p>Один вопрос на ленту: годится или нет. Ответ «нет» — с тем, что не так.</p>
</header>
<section class="figs"><table>
<tr><th>Размер, см</th><th>сейчас</th><th>новое</th><th>задано</th></tr>
<tr><td>Рост</td><td>172,0</td><td>168,1</td><td>168</td></tr>
<tr><td>Ширина плеч по дельтам</td><td>46,3</td><td>43,8</td><td>44</td></tr>
<tr><td>Обхват груди</td><td>106,5</td><td>101,6</td><td>100</td></tr>
<tr><td>Талия</td><td>90,4</td><td>94,0</td><td>90</td></tr>
<tr><td>Бёдра</td><td>104,5</td><td>101,0</td><td>100</td></tr>
<tr><td>Вес, кг</td><td>80</td><td>80</td><td>80</td></tr>
</table><p>Грудь, талия и бёдра измерены по мешу как обвод среза, натянутый поверх впадин; сантиметровая лента даёт на 1,5–3 см меньше.</p></section>
''' + '\n'.join(cards) + '\n</main>\n'
target = os.path.join(OUT, 'new_body.html')
open(target, 'w', encoding='utf-8').write(page)
print(target, round(os.path.getsize(target) / 1024), 'KB')
