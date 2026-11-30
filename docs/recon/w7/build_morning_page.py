"""The seventh window's page for the owner: every film of the window, each with what is on the left, what is on the right, where to
look and one question. What was switched on under the delegation is marked so. The videos are embedded as data URIs.

python -I docs/recon/w7/build_morning_page.py   -> Saved/Recon/w7/page/window7.html
"""
import base64
import html
import os

FILMS = os.path.join('Saved', 'Recon', 'w7', 'films', 'morning')
OUT = os.path.join('Saved', 'Recon', 'w7', 'page')
os.makedirs(OUT, exist_ok=True)

ON = [
    ('m7_l5_hand_090', 'L5 · Толчок вперёд двумя руками (4 м/с)', 'решение 174',
     'Было: тело падает плашмя, лицом в пол; голова бьётся о пол на скорости около 4 м/с.',
     'Стало: ладони идут вперёд к месту падения, локти сгибаются, тело ложится на руки, голова остаётся над полом (0,1 м/с).',
     'Руки и голова в момент касания, примерно через 0,3 с после толчка.'),
    ('m7_l5_hand_045', 'L5 · Толчок вперёд-влево (4 м/с)', 'решение 174',
     'Было: первым пола касается плечо, уже после корпуса.',
     'Стало: первым — левое предплечье, раньше корпуса и впереди груди.', 'Руки перед касанием.'),
    ('m7_l5_hand_135', 'L5 · Толчок вперёд-вправо (4 м/с)', 'решение 174',
     'Было: таз касается пола первым, руки по бокам.', 'Стало: правое предплечье первым, впереди груди.', 'Руки перед касанием.'),
    ('m7_l5_blow_000', 'L5 · Удар в грудь вбок, 200 Н·с', 'решение 174',
     'Было: тело падает на бок, ближняя рука подворачивается под него.',
     'Стало: грудь поворачивается к полу, ближняя рука выставлена вперёд, голова поднята. Дальняя рука касается пола вместе с корпусом '
     '(на 0,01–0,03 с позже): при таком сильном ударе тело летит почти горизонтально и успевает только так.',
     'Поворот груди к полу и ближняя рука; голова.'),
    ('m7_l5_blow_180', 'L5 · Удар в грудь вбок с другой стороны, 200 Н·с', 'решение 174',
     'Было: падение на бок.', 'Стало: поворот к полу, рука вперёд, голова поднята (как в предыдущей плёнке, зеркально).',
     'Поворот и рука.'),
    ('m7_l5_blow_045', 'L5 · Удар между вперёд и вбок, 200 Н·с', 'решение 174',
     'Было: плечо касается пола первым.', 'Стало: предплечье первым, впереди груди.', 'Руки перед касанием.'),
    ('m7_l5_blow_135', 'L5 · Удар между вперёд и вбок, с другой стороны', 'решение 174',
     'Было: таз первым.', 'Стало: предплечье первым.', 'Руки перед касанием.'),
    ('m7_l5_hand_270', 'L5 · Толчок назад (проверка: должно быть как было)', 'решение 174',
     'Падение назад, которое вы назвали хорошим.', 'То же самое: падения назад и нокдаун L5 не трогает (fall.plain_falls).',
     'Обе половины одинаковы.'),
    ('m7_l5_blow_270', 'L5 · Удар назад (проверка: должно быть как было)', 'решение 174',
     'Падение назад.', 'То же самое.', 'Обе половины одинаковы.'),
    ('w7_wallside', 'Удар вбок к стене, 200 Н·с', 'решение 174, исправление после независимого чтения',
     'Было: тело ударяется о стену, сползает по ней и падает.',
     'Стало: рука встречает стену, тело упирается в неё и остаётся на ногах, отходит от стены (вы просили ладонь на стену, решение 153).',
     'Рука у стены и то, что тело не падает.'),
    ('m7_l6_getup_back', 'L6 · Подъём со спины', 'решения 175 и 177',
     'Было: в начале подъёма руки рывком сгибаются к груди за 0,15 с («как будто включилась анимация»).',
     'Стало: тело собирается по частям за 1,2 с — корпус и голова, потом руки, потом ноги. Подъём на 0,6 с дольше.',
     'Первая секунда подъёма: руки.'),
    ('m7_l6_getup_front', 'L6 · Подъём с живота', 'решения 175 и 177',
     'Было: рывок рук и ног в начале.', 'Стало: сборка по частям.', 'Первая секунда.'),
    ('m7_l6_getup_laid_back_left', 'L6 · Подъём лёжа на спине и левом боку', 'решения 175 и 177',
     'Было: рывок в начале.', 'Стало: сборка по частям.', 'Первая секунда.'),
    ('m7_l6_getup_laid_front_right', 'L6 · Подъём лёжа на животе и правом боку (53°)', 'решения 175 и 177',
     'Было: тело перекатывается, верхнее колено рывком подтягивается к груди, рука выбрасывается вперёд.',
     'Стало: тело почти на животе, поэтому не перекатывается, а сразу встаёт с поочерёдной сборкой (перекат теперь только от 60°).',
     'Колено и рука в начале.'),
    ('w7_guard', 'L7 · Рука подходит к лицу на 32 см', 'решение 176; только в сеансе с -Perception',
     'Было: одна рука вытянута к чужой руке на уровне плеча («как будто протягивает руку поздороваться»).',
     'Стало: оба предплечья подняты перед лицом, кисти по бокам лица, локти вниз, ладони к угрозе.',
     'Руки, когда чужая рука остановилась у лица.'),
]
OFF = [
    ('w7_rollC', 'Перекат: поза мягче (при нуле)', 'не включено',
     'Сейчас: перекат с бока на живот, бедро на 90°, колено на 100°, рука на 90°.',
     'Проба: бедро 60° без отведения, колено 70°, рука 60°. На стенде рывок перекатов ниже на 20–30%, сданных попыток не больше, чем сейчас.',
     'Верхняя нога и рука в начале переката.'),
    ('w7_l4head', 'L4 при подъёме: удар 15 Н·с в голову (при нуле)', 'не включено',
     'Сейчас: голова почти не сдвигается от удара (3 см за 0,2 с; стоя — 18–19 см).',
     'Проба: удар освобождает голову и соседние части от тяги мира: 7 см. С этим падает один сценарий (рука, хватающая встающее тело).',
     'Голова в момент удара.'),
    ('w7_tablething', 'Толчок вбок к столу, 200 Н·с (при нуле)', 'не включено',
     'Сейчас: тело падает грудью на столешницу, кисти свешиваются, голова ударяется о стол.',
     'Проба: ближняя рука нацелена на столешницу и ложится на неё; голова мягче (2,0 м/с вместо 2,4). Дальняя рука не успевает.',
     'Ближняя рука и голова.'),
]


def card(index, entry, on):
    name, title, tag, left, right, look = entry
    with open(os.path.join(FILMS, name + '.mp4'), 'rb') as f:
        data = base64.b64encode(f.read()).decode('ascii')
    words = ('БЫЛО', 'СТАЛО') if on else ('СЕЙЧАС', 'ПРОБА')
    state = '<span class="pill on">включено</span>' if on else '<span class="pill off">при нуле</span>'
    return f'''
<section class="film" id="film-{index}">
  <header><span class="num">{index}</span><h3>{html.escape(title)}</h3>{state}</header>
  <video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
  <dl>
    <dt>Слева, {words[0]}</dt><dd>{html.escape(left)}</dd>
    <dt>Справа, {words[1]}</dt><dd>{html.escape(right)}</dd>
    <dt>Куда смотреть</dt><dd>{html.escape(look)}</dd>
  </dl>
  <p class="ask">Годится? <span class="src">{html.escape(tag)}</span></p>
</section>'''


cards_on = ''.join(card(i, e, True) for i, e in enumerate(ON, 1))
cards_off = ''.join(card(i, e, False) for i, e in enumerate(OFF, len(ON) + 1))
page = f'''<title>Седьмое окно: плёнки</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* Layout: one column of film cards, a summary block on top; utilitarian, readable on a phone. */
:root {{
  --bg: #f3f4f1; --fg: #1c2119; --muted: #5b6455; --card: #ffffff; --line: #d6dbd0; --accent: #4f6b2a; --on: #2f7d32; --off: #8a6d1f;
  --body: "Inter", system-ui, sans-serif; --head: "Space Grotesk", "Inter", system-ui, sans-serif;
}}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; --on: #7fcf83; --off: #e0bf62; color-scheme: dark }} }}
:root[data-theme="dark"] {{
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; --on: #7fcf83; --off: #e0bf62; color-scheme: dark }}
body {{ background: var(--bg); color: var(--fg); font-family: var(--body); font-size: 15px; line-height: 1.5;
  padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); padding-block: 24px 48px; }}
main {{ max-width: 760px; margin: 0 auto; display: grid; gap: 20px; }}
h1, h2, h3 {{ font-family: var(--head); text-wrap: balance; margin: 0; }}
h1 {{ font-size: 1.6rem; }} h2 {{ font-size: 1.2rem; margin-top: 12px; }} h3 {{ font-size: 1.02rem; }}
.summary {{ background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px 18px; }}
.summary ul {{ margin: 8px 0 0; padding-left: 20px; display: grid; gap: 6px; }}
.film {{ background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 14px; display: grid; gap: 10px; min-width: 0; }}
.film header {{ display: flex; align-items: center; gap: 10px; flex-wrap: wrap; }}
.num {{ font-family: var(--head); font-variant-numeric: tabular-nums; color: var(--accent); font-weight: 700; min-width: 1.6em; }}
.pill {{ font-size: 0.75rem; letter-spacing: 0.04em; text-transform: uppercase; border: 1px solid currentColor; border-radius: 999px; padding: 1px 8px; margin-left: auto; }}
.pill.on {{ color: var(--on); }} .pill.off {{ color: var(--off); }}
video {{ width: 100%; max-width: 100%; border-radius: 6px; background: #000; }}
dl {{ margin: 0; display: grid; grid-template-columns: max-content 1fr; gap: 4px 12px; }}
dt {{ color: var(--muted); font-size: 0.85rem; }} dd {{ margin: 0; min-width: 0; }}
@media (max-width: 520px) {{ dl {{ grid-template-columns: 1fr; }} dd {{ margin-bottom: 6px; }} }}
.ask {{ margin: 0; font-weight: 600; }} .src {{ font-weight: 400; color: var(--muted); font-size: 0.85rem; margin-left: 8px; }}
p {{ margin: 0; }} .muted {{ color: var(--muted); }}
</style>
<main>
  <h1>Седьмое окно, 30 ноября — 1 декабря</h1>
  <section class="summary">
    <p>Каждая плёнка — две половины одного и того же: слева как было (или как сейчас), справа новое. Под каждой один вопрос.</p>
    <h2>Включено под вашим делегированием</h2>
    <ul>
      <li><b>L5, падение на руки</b> (решение 174): на оценочной карте руки первыми в 100% падений от толчка и в 71% от ударов (было 40% и 43%; два удара назад-вбок L5 оставляет как было), голова бьётся о пол в 0% падений (было 30% и 25%), её скорость 0,15 и 0,36 м/с (было 4,28 и 0,79), 26 Дж. Падения назад и нокдаун не тронуты. Плёнки 1–10.</li>
      <li><b>L6, подъём без рывка</b> (решения 175 и 177): сборка по частям за 1,2 с; тело, лежащее почти на спине или животе, больше не перекатывается. Рывок кисти в первые 1,2 с подъёма вдвое меньше: наибольшее изменение скорости между кадрами 38–47 м/с² вместо 78–93 (медиана по стенду). Время подъёма от первого движения до стояния 4,7 с вместо 4,1 (граница 4,2 записана для людей 20–50 лет; лишние 0,6 с вы приняли в решении 145). Плёнки 11–14.</li>
      <li><b>L7, охрана лица обеими руками</b> (решение 176): действует только в сеансе с <code>-Perception</code>. Плёнка 15.</li>
    </ul>
    <h2>Не сделано</h2>
    <ul>
      <li>«На обе руки» при падении вбок от удара 200 Н·с: дальняя рука касается пола вместе с корпусом, не раньше. Испробовано пять способов.</li>
      <li>Тело, повисшее на столешнице, не отталкивается руками и не встаёт: ни один записанный подъём не начинается из такой позы.</li>
    </ul>
    <p class="muted">Все таблицы проходят на каждом включении: набор 294 из 295, матрица толчков 160 из 160, нокдауны 8 из 8, стенд на трёх сидах 149 из 150, хваты 93 из 93, наибольший скачок команды 402 Н·м (граница 439).</p>
  </section>
  <h2>Включено: да или нет?</h2>
  {cards_on}
  <h2>При нуле: включать?</h2>
  {cards_off}
</main>
'''
path = os.path.join(OUT, 'window7.html')
with open(path, 'w', encoding='utf-8') as f:
    f.write(page)
print(path, round(os.path.getsize(path) / 1e6, 1), 'MB')
