# Builds the page of L2 (the legs: the step and the stance): thirteen films of two halves, today's body on the left and
# the body with L2's switches on at the right, the words in the picture; what each half did, read from its run, where to
# look, and one question a film. Each video is embedded as a data URI.
#   python -I docs\recon\living\build_l2_page.py   -> Saved\Recon\living\l2\page\living_body_l2.html
# (make_l2_films.py ... join first.)
import base64, html, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l2')
PAIRS_DIR = os.path.join(HERE, 'pairs')
OUT = os.path.join(HERE, 'page')
os.makedirs(OUT, exist_ok=True)

# group, pair, title, today's body, the trial, where to look, the question
FILMS = [
    ('Шаг от толчка', 'l2_chest_30', 'Грудь спереди, 30 Н·с',
     'Тело отклоняется назад и возвращается на место. Шага нет.',
     'Правая нога отрывается через 0,11 с после удара (в первом показе через 0,36 с) и шагает назад на 18 см; через 0,4 с после её приземления левая встаёт рядом. Тело остаётся в 26 см позади.',
     'На ноги с 0,3 по 1,6 секунды ленты. Лента изменилась после вашего замечания о ленте 3: нога идёт сразу.',
     'Шаг назад, начатый сразу, так же хорош, как тот, что вы одобрили?'),
    ('Шаг от толчка', 'l2_chest_80', 'Грудь спереди, 80 Н·с',
     'Левая нога шагает назад на 49 см, через полторы секунды она же возвращается вперёд. Тело кончает в 6 см от места, где стояло.',
     'Правая нога шагает назад на 48 см, левая встаёт рядом с ней. Тело остаётся в 46 см позади и назад не возвращается.',
     'На то, где тело стоит в конце, и какая нога шагает первой.',
     'После такого толчка тело ведёт себя так, как вы описали?'),
    ('Шаг от толчка', 'l2_back_40', 'Спина между лопаток, 40 Н·с',
     'Тело наклоняется вперёд и возвращается. Шага нет.',
     'Правая нога отрывается через 0,11 с после удара (в первом показе через 0,36 с), шагает вперёд на 28 см, левая встаёт рядом. Тело остаётся в 23 см впереди.',
     'На то, когда нога пошла: вы сказали, что она должна идти в момент толчка, а не после него.',
     'Теперь нога идёт вовремя?'),
    ('Шаг от толчка', 'l2_face_20', 'Лицо спереди, 20 Н·с',
     'Голова уходит назад, рука идёт к лицу. Шага нет.',
     'То же, и правая нога сразу делает полушаг назад на 11 см, левая за ней. Тело остаётся в 14 см позади.',
     'На ноги: шаг маленький.',
     'Полушаг назад здесь к месту?'),
    ('Шаг от толчка', 'l2_two_chest', 'Два удара в грудь подряд, по 30 Н·с через 0,4 с',
     'После первого удара тело только отклоняется; после второго левая шагает назад на 34 см и через полторы секунды возвращается.',
     'После первого удара правая нога шагает назад на 18 см; второй удар приходит, когда она только встала. Тело принимает его в этой стойке, левая нога встаёт рядом, тело остаётся в 25 см позади. Не падает (ваш ответ 29 ноября: «Без падения»; правило падения от второго удара построено и выключено).',
     'На то, как второй удар застаёт тело сразу после шага.',
     'Решено: без падения.'),
    ('Удары по ногам', 'l2_thigh_front', 'Левое бедро спереди, 60 Н·с',
     'Правая нога шагает назад на 18 см и через секунду возвращается на прежнее место.',
     'Правая нога шагает назад на 18 см, ударенная левая сразу делает полушаг назад следом. Тело остаётся в 26 см позади.',
     'Первой шагает не ударенная нога, а правая; ударенная идёт второй. Первой ударенной ногой тело делало семь шагов.',
     'Полушаг назад ударенной ногой вторым по счёту годится?'),
    ('Удары по ногам', 'l2_kick_knee', 'Удар ногой под левое колено сзади',
     'Колено сгибается на 17°, шага нет, ноги остаются врозь: 38 см в ширину и 37 вперёд-назад.',
     'Колено подгибается до 65°, таз проседает на 14 см. Ударенная нога ставится вперёд на 34 см, правая встаёт рядом. В конце стойка собрана, тело в 55 см впереди.',
     'На колено сразу после удара и на стопы в конце.',
     'Так нога подгибается от лёгкого удара под колено, как вы описывали? И стойка в конце собрана?'),
    ('Удары по ногам', 'l2_kick_shin', 'Удар ногой в левую голень спереди',
     'Девять шагов за две секунды, ноги крест-накрест; в конце ленты тело ещё переставляет ноги.',
     'Два шага: ударенная нога ставится назад на 22 см, правая встаёт рядом. Тело стоит ровно в 50 см позади.',
     'На число шагов и на стойку в конце.',
     'Танец ног ушёл?'),
    ('Удары по ногам', 'l2_kick_ankle_back', 'Подсечка: удар ногой в левую лодыжку сзади',
     'Правая нога шагает накрест за левой, её колено проваливается до 58°; позже левая возвращается на место.',
     'Ударенная левая нога сама ставится вперёд на 36 см, правая встаёт рядом. Опорное колено всё ещё сгибается до 55°.',
     'На правое колено в момент, когда левая нога ушла вперёд.',
     'Стало лучше? Провал в колене остался, скажите, мешает ли он.'),
    ('Удары по ногам', 'l2_kick_ankle_side', 'Подсечка: удар ногой в левую лодыжку снаружи',
     'Правая нога отрывается от пола на полсекунды и опускается почти туда же: тот рывок вверх-вниз, о котором вы говорили.',
     'То же самое: эта лента не изменилась. Убрать рывок, начав шаг правой раньше, получилось только ценой рывка в мышцах выше допустимого (583 Н·м при пределе 439), и я это убрал.',
     'Половины одинаковые.',
     'Оставить как есть до мягких ног после L8, или искать дальше сейчас?'),
    ('Колено', 'l2_knee_light', 'Левое бедро сзади, 40 Н·с (лента 12 прошлого показа)',
     'Колено сгибается на 7° и сразу выпрямляется.',
     'Колено сгибается на 28° и за десятую долю секунды выпрямляется. Шага нет, равновесие не теряется.',
     'На левое колено в первые 0,3 с после удара. Разница небольшая; заметно нога подгибается на ленте удара ногой под колено выше.',
     'Этого довольно для лёгкого удара в бедро, или нога должна подгибаться сильнее?'),
    ('Колено', 'l2_knee_hard', 'Левое бедро сзади, 120 Н·с',
     'Три шага вперёд, тело стоит в 72 см впереди.',
     'Нога выбита из-под тела: оно падает на спину и через шесть секунд встаёт. Правило простое, как у удара в голову: удар сзади у колена от 70 Н·с валит.',
     'На то, как тело идёт вниз.',
     'Сильный удар под колено должен валить так? Правило достаёт до середины бедра: в таблице толчков упали 11 толчков в бедро сзади (шесть по 80 Н·с и пять по 200 Н·с), которые тело раньше выдерживало. Его можно сузить до самого колена.'),
    ('Стена', 'l2_wall', 'Толчок вбок в стену, 200 Н·с',
     'Тело приваливается к стене, через полторы секунды пытается собрать стойку, делает семь шагов и падает. Мышцы добавляют 95 Дж.',
     'Те же три шага к стене и от неё, затем правая нога встаёт рядом с левой. Тело стоит. Мышцы не добавляют энергии.',
     'На то, что происходит после 3-й секунды ленты.',
     'Теперь у стены выглядит естественно?'),
    ('Задержки человека', 'l2_delay_chest_30', 'Грудь спереди, 30 Н·с: шаг сразу и шаг с задержками человека',
     'Слева (БЕЗ ЗАДЕРЖЕК) тело как включено сейчас: правая нога отрывается от пола через 0,11 с после удара, левая приставляется через 0,7 с.',
     'Справа (С ЗАДЕРЖКАМИ) рефлекс через 0,09 с и решение о шаге через 0,15 с, как у человека: нога отрывается через 0,18 с, шагает левая, вторая приставляется через 0,9 с. Цена: один нокдаун из восьми успокаивается только через 3,2 с (предел 3), и после 80 Н·с тело четыре раза из сорока не шагает вовсе.',
     'На первые полсекунды после удара: когда нога отрывается от пола.',
     'Оставить шаг сразу (как слева), или задержки человека выглядят живее? Я оставил «сразу»: вы сказали «сразу лучше», и задержки пока не проходят нокдауны.'),
]


# What the owner said of a film on 29 November 2026 (decision 113); the films without an entry wait for the owner's look.
ANSWERS = {
    'l2_chest_30': '«Да», и о шаге, начатом сразу: «Да, сразу лучше».',
    'l2_chest_80': '«Да».',
    'l2_back_40': '«Нужно ещё раньше и вторая должна следовать за первой ногой быстрее, как когда человека толкнули. Сейчас он как будто просто делает шаг. А должен как бы ловить равновесие ногами после толчка.» Решено вами: принять как есть и довести мягкими ногами после L8.',
    'l2_face_20': '«Да».',
    'l2_two_chest': '«Должно упасть», затем о падении: «Давай пока оставим как сейчас!», и на уточнение: «Без падения».',
}


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


sections, links, number = [], [], 0
groups = []
for film in FILMS:
    if film[0] not in groups:
        groups.append(film[0])
for index, group in enumerate(groups, 1):
    cards = []
    for g, pair, title, now, trial, look, ask in FILMS:
        if g != group:
            continue
        number += 1
        said = ANSWERS.get(pair)
        closing = ('<p class="said"><span>Ваш ответ 29 ноября</span> {}</p>'.format(esc(said)) if said
                   else '<p class="ask"><span class="open">Ждёт вашего взгляда</span> {}</p>'.format(esc(ask)))
        cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Сейчас</dt><dd>{now}</dd></div><div><dt>Проба</dt><dd>{trial}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
{closing}</figcaption></figure>'''.format(n=number, src=data_uri(os.path.join(PAIRS_DIR, pair + '.mp4')), title=esc(title), now=esc(now),
                                         trial=esc(trial), look=esc(look), closing=closing))
    sections.append('<section id="g{i}"><h2>{title}</h2><div class="grid">{cards}</div></section>'.format(i=index, title=esc(group), cards=''.join(cards)))
    links.append('<a href="#g{i}">{title}</a>'.format(i=index, title=esc(group)))

page = '''<title>Живое тело, L2</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
/* Layout: a short header, then the films one a row (each is two halves side by side), the picture first and under it what each half did. */
:root {{ --bg:#f4f5f3; --surface:#ffffff; --fg:#1c2421; --muted:#5d6a64; --line:#d8ded9; --accent:#1f6f8b;
  --display:"Manrope","Inter",system-ui,sans-serif; --body:"Inter",system-ui,-apple-system,"Segoe UI",sans-serif; }}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }} }}
:root[data-theme="dark"] {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }}
* {{ box-sizing:border-box; }}
body {{ background:var(--bg); color:var(--fg); font-family:var(--body); font-size:15px; line-height:1.55;
  padding-left:max(16px, env(safe-area-inset-left, 0px)); padding-right:max(16px, env(safe-area-inset-right, 0px)); padding-block:28px 56px; }}
main {{ max-width:1120px; margin:0 auto; display:grid; gap:34px; }}
h1, h2, h3 {{ font-family:var(--display); margin:0; text-wrap:balance; }}
h1 {{ font-size:28px; }} h2 {{ font-size:22px; }} h3 {{ font-size:17px; }}
header, section {{ display:grid; gap:14px; min-width:0; }}
.lede {{ color:var(--muted); max-width:72ch; margin:0; }}
nav {{ display:flex; flex-wrap:wrap; gap:8px 16px; font-weight:500; }}
a {{ color:var(--accent); }}
a:focus-visible, video:focus-visible {{ outline:2px solid var(--accent); outline-offset:2px; }}
.grid {{ display:grid; gap:18px; }}
.card {{ margin:0; background:var(--surface); border:1px solid var(--line); border-radius:10px; overflow:hidden; display:grid; align-content:start; min-width:0; }}
video {{ width:100%; max-width:100%; display:block; background:#000; aspect-ratio:1120/470; object-fit:contain; }}
figcaption {{ padding:14px 16px 16px; display:grid; gap:10px; min-width:0; }}
.num {{ margin:0; font-size:12.5px; font-weight:600; letter-spacing:.06em; text-transform:uppercase; color:var(--accent); font-variant-numeric:tabular-nums; }}
dl {{ margin:0; display:grid; gap:6px; }}
dl div {{ display:grid; grid-template-columns:8.5rem minmax(0, 1fr); gap:4px 12px; }}
dt {{ color:var(--muted); font-weight:500; }}
dd {{ margin:0; max-width:78ch; }}
@media (max-width: 560px) {{ dl div {{ grid-template-columns:1fr; }} }}
.ask {{ margin:0; font-weight:600; }}
.said {{ margin:0; color:var(--muted); }}
.said span, .ask .open {{ display:inline-block; margin-right:8px; padding:1px 8px; border-radius:999px; border:1px solid var(--line); font-size:12.5px; font-weight:600; color:var(--fg); }}
.ask .open {{ border-color:var(--accent); color:var(--accent); }}
.note {{ margin:0; max-width:78ch; padding:12px 14px; border:1px solid var(--line); border-radius:10px; background:var(--surface); }}
</style>
<main>
<header>
<h1>Живое тело, L2</h1>
<p class="lede">Ноги: шаг от толчка и стойка. Четырнадцать лент из двух половин. Слева тело как сейчас (те же ленты, что вы уже видели), справа проба с новыми ногами; подписи СЕЙЧАС и ПРОБА стоят в кадре. Удар на всех лентах приходит в начале второй секунды. Под каждой лентой написано, что сделало тело в каждой половине, куда смотреть и один вопрос.</p>
<p class="note">Состояние на ночь 29 ноября. На ленты 1–5 вы ответили, ответы стоят под ними. Ленты 6–14 ждут вашего взгляда. Правая половина лент 1–13 включена в файлах по вашему поручению работать автономно: каждое решение — один переключатель, который возвращается одной правкой, если вы скажете «нет». Лента 14 — отдельная проба задержек человека; она не включена.</p>
<nav>{links}</nav>
</header>
{sections}
</main>'''.format(links=''.join(links), sections=''.join(sections))

out = os.path.join(OUT, 'living_body_l2.html')
with open(out, 'w', encoding='utf-8') as f:
    f.write(page)
print('written', out, round(os.path.getsize(out) / 1e6, 2), 'MB')
