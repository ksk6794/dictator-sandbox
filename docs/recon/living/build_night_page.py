# Builds the page of the films the owner's rows 29, 30 and 32 cite (30 November, the sixth window's morning): a shove spread
# over time with balance.chosen_step_push off and on, a side fall and a stumble with balance.step_ease_tilt_deg_per_s off and
# on, and the stand's trial that ends over the table. Each video is embedded as a data URI; the styles are the L3 page's.
#   python -I docs\recon\living\build_night_page.py   -> Saved\Recon\living\night\page\living_body_night.html
import base64, html, os, re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'living', 'night', 'page')
os.makedirs(OUT, exist_ok=True)

# group, film (under Saved\Films), title, what the halves are, where to look, the question
FILMS = [
    ('Строка 29. Толчок, растянутый во времени', os.path.join('w6_push_30', 'pair.mp4'), 'Толчок 30 Н·с в грудь за десятую секунды',
     'Слева как сейчас: тело покачивается и стоит. Справа первые 0,15 с нового касания считаются в шаг целиком: тело делает шаг назад и встаёт на шаг дальше.',
     'На ноги сразу после толчка (он приходит через десятую секунды после начала ленты).',
     'Толчок 30 Н·с, растянутый на десятую секунды, должен отшагиваться, как удар 30 Н·с (справа), — или верно, как слева?'),
    ('Строка 30. Шаг наклонённого тела и самый большой скачок команды', os.path.join('w6_tilt_side', 'pair.mp4'), 'Падение вбок от удара 200 Н·с',
     'Слева как сейчас. Справа второй шаг падающего тела входит мягче (по времени наклона таза): скачок команды 274 Н·м вместо 439.',
     'На второй шаг перед падением и на то, как тело ложится. Справа тело затихает на 1,7 с позже (3,06 с вместо 1,37): это случайность падения, от значения к значению она меняется от 1,0 до 5,2 с.',
     'Видна ли разница между половинами? Если нет — правило можно включать по цифрам.'),
    ('Строка 30. Шаг наклонённого тела и самый большой скачок команды', os.path.join('w6_tilt_stumble', 'pair.mp4'), 'Удар 200 Н·с в бедро: тело спотыкается и остаётся на ногах',
     'Слева как сейчас, справа с правилом. Это тело после удара устояло: правило не должно ему мешать.',
     'На шаги: остаётся ли тело на ногах так же уверенно.',
     'Справа тело ловит равновесие не хуже, чем слева?'),
    ('Строка 32. Тело, упавшее на стол', os.path.join('w6_on_the_table', 'film.mp4'), 'Падение на стол: девять секунд висит на столешнице',
     'Одна лента, тело как сейчас (падение 37 третьего набора стенда вставаний). Удар приходит в начале ленты; тело падает туловищем на столешницу, ноги на полу.',
     'На девять секунд на столе: каждые две секунды тело пробует встать, и попытка бросается в первый же тик, потому что ни одна запись вставания не начинается из такого положения. Потом оно сползает, лежит и встаёт с пола.',
     'Человек в таком положении отталкивается руками от стола и встаёт. Заняться этим вместе с руками на столешнице (L5) или позже?'),
]


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


style = re.search(r'<style>\n(.*?)</style>', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_l3_page.py'), encoding='utf-8').read(), re.S).group(1)
style = style.replace('{{', '{').replace('}}', '}')

groups = []
for film in FILMS:
    if film[0] not in groups:
        groups.append(film[0])
sections, number = [], 0
for index, group in enumerate(groups, 1):
    cards = []
    for g, film, title, halves, look, ask in FILMS:
        if g != group:
            continue
        number += 1
        cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Что на ленте</dt><dd>{halves}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
<p class="ask"><span class="open">Ждёт вашего взгляда</span> {ask}</p></figcaption></figure>'''.format(
            n=number, src=data_uri(os.path.join(FILMS_DIR, film)), title=esc(title), halves=esc(halves), look=esc(look), ask=esc(ask)))
    sections.append('<section id="g{i}"><h2>{title}</h2><div class="grid">{cards}</div></section>'.format(i=index, title=esc(group), cards=''.join(cards)))

page = '''<title>Живое тело, ленты утра</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
{style}</style>
<main>
<header>
<h1>Живое тело, ленты утра</h1>
<p class="lede">Четыре ленты к строкам 29, 30 и 32 списка. Три из них из двух половин: слева тело как сейчас, справа с выключателем, построенным этой ночью; подписи стоят в кадре. Под каждой написано, что на ней, куда смотреть и один вопрос.</p>
<p class="note">Ничего из этого не включено. Строка 29: шаг от 30 Н·с в грудь выполняется для удара, а толчок, растянутый на 0,05–0,1 с, тело сейчас выстаивает; с выключателем таблицы растянутых толчков проходят целиком (160 из 160), остальные таблицы как сейчас. Строка 30: самый большой скачок команды в наборе, 439 Н·м (457 на плоских кистях), это начало шага у наклонённого тела; с правилом он 352 Н·м (407 на плоских кистях), толчки 160 из 160, вставание 150 из 150. Строка 32: для сведения, кода под неё нет.</p>
</header>
{sections}
</main>'''.format(style=style, sections=''.join(sections))
path = os.path.join(OUT, 'living_body_night.html')
open(path, 'w', encoding='utf-8').write(page)
print('written', path, round(os.path.getsize(path) / 1e6, 2), 'MB')
