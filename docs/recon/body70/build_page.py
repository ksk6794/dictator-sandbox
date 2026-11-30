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
     'Лежит так же. Дыхание видно по плечам; пауз дольше секунды нет. Угол ключиц в позе дыхания пересчитан по их длине (8° → 8,9°).',
     'На плечи и грудь с 2-й секунды ленты.',
     'Годится?'),
    ('f2_breath_chest', 'Дыхание лёжа на груди (L1)',
     'Сбит ударом в спину, лежит на груди. Поднимается середина спины.',
     'Ложится на грудь, но больше на бок (корпус повёрнут к полу на 30° против 46°), поэтому дыхание наполовину «грудное», наполовину «спинное»; есть паузы до 1,9 с.',
     'На спину и плечи.',
     'Дыхание у нового тела на груди видно — годится?'),
    ('f3_chest_30', 'Шаг от 30 Н·с в грудь (L2)',
     'Шаг назад, вторая нога приставляется; тело остаётся в 26 см позади.',
     'Шаг назад и приставление с поправкой (три постановки стоп); тело в 25 см позади, встало за 1,19 с.',
     'На ноги с 0,3 по 1,6 с ленты.',
     'Годится?'),
    ('f4_chest_80', 'Шаг от 80 Н·с в грудь (L2)',
     'Два шага, тело остаётся в 45 см позади.',
     'Три постановки стоп, тело в 40 см позади, встало за 1,43 с.',
     'На то, сколько шагов и где тело стоит в конце.',
     'Годится?'),
    ('f5_back_40', 'Толчок в спину 40 Н·с, ловля ногами (L2, решение 148)',
     'Шаг вперёд, ноги ловят тело; в 20 см впереди, встало за 0,9 с.',
     'Шаг вперёд и ловля; в 16 см впереди, встало за 1,41 с — ловит медленнее.',
     'На ноги: как быстро вторая нога ловит.',
     'Годится?'),
    ('f6_two_blows', 'Два удара в грудь по 30 Н·с через 0,4 с (L2, решение 149)',
     'Оба удара видны, три шага; тело в 35 см позади.',
     'Оба удара видны, четыре постановки стоп; тело в 32 см позади.',
     'На второй удар и шаг после него.',
     'Годится?'),
    ('f7_thigh_60', 'Удар в бедро спереди 60 Н·с (L2)',
     'Шаг и приставление; тело в 25 см позади.',
     'То же; тело в 23 см позади.',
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

belly = base64.b64encode(open(os.path.join(REPO, 'Saved', 'Recon', 'body70', 'tone', 'belly.png'), 'rb').read()).decode('ascii')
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
img, video { width: 100%; max-width: 100%; border-radius: 4px; background: #000; }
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
<section class="film" id="belly"><h2><span class="num">0</span>Живот: было и стало</h2>
<img alt="Новое тело сбоку и спереди: прежняя сборка и подтянутая" src="data:image/png;base64,{belly}">
<dl><div><dt>Было</dt><dd>Первая и третья картинки: мышечный тонус пресета −1,84, обхват на уровне пупка 104 см, кожа тела с текстурой № 8 (бугры).</dd></div>
<div><dt>Стало</dt><dd>Вторая и четвёртая: мышечный тонус 0, жир −1, обхват на уровне пупка 94 см, грудь не висит; текстура кожи тела № 6 — возрастная на руках и груди, на животе гладкая.</dd></div></dl>
<p class="q">Живот старый, но подтянутый — годится? <span class="answer">да / нет</span></p></section>
<section class="figs"><table>
<tr><th>Размер, см</th><th>сейчас</th><th>новое</th><th>задано</th></tr>
<tr><td>Рост</td><td>172,0</td><td>168,3</td><td>168</td></tr>
<tr><td>Ширина плеч по дельтам</td><td>46,3</td><td>43,9</td><td>44</td></tr>
<tr><td>Обхват груди</td><td>106,5</td><td>101,7</td><td>100</td></tr>
<tr><td>Талия</td><td>90,4</td><td>93,7</td><td>90</td></tr>
<tr><td>Бёдра</td><td>104,5</td><td>98,0</td><td>100</td></tr>
<tr><td>Вес, кг</td><td>80</td><td>80</td><td>80</td></tr>
</table><p>Грудь, талия и бёдра измерены по мешу как обвод среза, натянутый поверх впадин; сантиметровая лента даёт на 1,5–3 см меньше.</p></section>
'''.replace('{belly}', belly) + '\n'.join(cards) + '\n</main>\n'
target = os.path.join(OUT, 'new_body.html')
open(target, 'w', encoding='utf-8').write(page)
print(target, round(os.path.getsize(target) / 1024), 'KB')
