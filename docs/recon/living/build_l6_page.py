# Builds the page of L6's trials (the get-up's start): three get-ups, each a film of two halves, today's start and a trial's,
# for two trials: the start crossed part by part within today's 0.6 s (getup.start_order), and the body gathering itself part
# by part over 1.2 s while the clip's clock waits (getup.start_order with ease_s and start_order_s 1.2). Under each film what
# each half did, read from its run, where to look, and one question. Each video is embedded as a data URI. The page's styles
# are those of the L3 page (build_l3_page.py).
#   python -I docs\recon\living\make_pairs.py Saved\Recon\living\l6\pairs.json; film.ps1 -Films ...; make_pairs.py ... join
#   (the same for Saved\Recon\living\l6\pairs2.json)
#   python -I docs\recon\living\build_l6_page.py   -> Saved\Recon\living\l6\page\living_body_l6.html
import base64, html, json, os, re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l6')
OUT = os.path.join(HERE, 'page')
os.makedirs(OUT, exist_ok=True)

FIRST = 'Первая проба: по частям, за те же 0,6 с'
SECOND = 'Вторая проба: тело собирается 1,2 с, запись ждёт'
# What the held stands gave, filled in when they were run (a sentence of the note).
HOLDS = 'Одна рука на груди: вырываются 34 (первая) и 40 (вторая) из 150 при 32 сейчас, граница 20–60; две руки: никто и один, граница не больше 5 (в конце встают 146 и 147 при 149 сейчас; с одной рукой 147 и 146 при 146).'
# group, folder of pairs, pair, title, where to look, the question
FILMS = [
    (FIRST, 'pairs', 'l6_back', 'Со спины',
     'На руки в первые полсекунды: слева они сразу сгибаются к груди вместе со всем телом, справа сначала собирается туловище, потом руки, потом ноги.',
     'Рывок в начале (ваши слова: «как будто "активируется анимация"») справа ушёл или стал меньше? Или разницы не видно?'),
    (FIRST, 'pairs', 'l6_front', 'С живота',
     'На руки и на ноги в первые полсекунды: слева руки и ноги расходятся разом, справа по очереди.',
     'Так начало вставания с живота выглядит естественнее?'),
    (FIRST, 'pairs', 'l6_side', 'После падения вбок (удар 200 Н·с)',
     'На начало вставания тела, которое после удара сбоку лежит на животе вполоборота: запись берётся не с начала, а с 0,77 с.',
     'А здесь разница видна? (Начало с бока, о котором вы сказали «держится на левой руке и ноге», и перекат — отдельный шаг плана, в пробе его нет.)'),
    (SECOND, 'pairs2', 'l6g_back', 'Со спины',
     'На первую секунду: справа тело не срывается в позу, а собирается: туловище, руки, ноги; подъём начинается на 0,6 с позже, чем слева.',
     'Так рывка нет? И не слишком ли медленно: вставание занимает 3,8 с вместо 3,2?'),
    (SECOND, 'pairs2', 'l6g_front', 'С живота',
     'На руки и на ноги в первую секунду, и на мах руками в её конце: проба его только отодвигает (кисть 5,4 м/с слева и 5,3 справа).',
     'Начало стало спокойнее? А мах руками в конце первой секунды читается как рывок?'),
    (SECOND, 'pairs2', 'l6g_side', 'После падения вбок (удар 200 Н·с)',
     'На начало вставания тела, которое лежит на животе вполоборота.',
     'И здесь?'),
]


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


def num(value, digits=1):
    return (('%.' + str(digits) + 'f') % value).replace('.', ',')


def told(tag):
    # What a half did, from its run: the first get-up's start and when the body first stood.
    m = json.load(open(os.path.join(REPO, 'Saved', 'Films', tag, 'metrics.json'), encoding='utf-8-sig'))
    first = (m['control']['get_up'].get('first_seconds') or [{}])[0]
    took = [e for e in m['control'].get('events', []) if e.get('type') == 'state' and e.get('state') == 'standing' and e.get('previous_state') == 'get_up']
    # (hand_travel_03_cm: the larger of the two hands' displacements, in a straight line, 0.3 s after the get-up began;
    # hand_mps_12 and hand_accel_12_mps2: the fastest a hand went, and the largest change of a hand's velocity from one frame to
    # the next over the frame's time, in the first 1.2 s: the whole of either trial's start.)
    parts = ['кисть за первые 0,3 с смещается на ' + num(first.get('hand_travel_03_cm', 0.0), 0) + ' см (большее из двух)']
    if 'hand_mps_12' in first:
        parts.append('в первые 1,2 с кисть разгоняется до ' + num(first['hand_mps_12']) + ' м/с, а её скорость меняется за кадр не больше чем на ' +
                     num(first['hand_accel_12_mps2'], 0) + ' м/с² (стопа: ' + num(first['foot_mps_12']) + ' м/с и ' + num(first['foot_accel_12_mps2'], 0) + ' м/с²)')
    if took:
        parts.append('тело в первый раз стоит через ' + num(took[0]['t'] - first.get('t', took[0]['t'])) + ' с после начала')
    text = '; '.join(parts)
    return text[0].upper() + text[1:] + '.'


style = re.search(r'<style>\n(.*?)</style>', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_l3_page.py'), encoding='utf-8').read(), re.S).group(1)
style = style.replace('{{', '{').replace('}}', '}')

groups = []
for film in FILMS:
    if film[0] not in groups:
        groups.append(film[0])
sections, links, number = [], [], 0
for index, group in enumerate(groups, 1):
    cards = []
    for g, folder, pair, title, look, ask in FILMS:
        if g != group:
            continue
        number += 1
        cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Сейчас</dt><dd>{now}</dd></div><div><dt>Проба</dt><dd>{trial}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
<p class="ask"><span class="open">Ждёт вашего взгляда</span> {ask}</p></figcaption></figure>'''.format(
            n=number, src=data_uri(os.path.join(HERE, folder, pair + '.mp4')), title=esc(title), now=esc(told(pair + '_a')), trial=esc(told(pair + '_b')),
            look=esc(look), ask=esc(ask)))
    sections.append('<section id="g{i}"><h2>{title}</h2><div class="grid">{cards}</div></section>'.format(i=index, title=esc(group), cards=''.join(cards)))
    links.append('<a href="#g{i}">{title}</a>'.format(i=index, title=esc(group)))

page = '''<title>Живое тело, L6</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
{style}</style>
<main>
<header>
<h1>Живое тело, L6</h1>
<p class="lede">Начало вставания: две пробы. Три вставания, каждое лентой из двух половин: слева как сейчас, справа проба; подписи стоят в кадре. Лента начинается за десятую секунды до начала вставания. Под каждой написано, что произошло в каждой половине (цифры прочитаны из тех же прогонов), куда смотреть и один вопрос.</p>
<p class="note">Обе пробы выключены. Сейчас в начале вставания вся поза разом, одной долей за 0,3 с, переходит от того, как тело лежит, к первой позе записи; об этом вы сказали: «сгибает руки под прямым углом на уровне груди и делает это очень резко, рывком… как будто "активируется анимация"» и «расставляет руки и ноги тоже рывком, как будто подгоняет тело под анимацию подъема». Рывок измерен цифрой: наибольшее изменение скорости кисти между двумя кадрами за первые 1,2 с вставания. <b>Первая проба</b> (ленты 1–3): тело собирается по частям, сначала туловище и голова, затем руки, затем ноги, но за те же 0,6 с, за которые мышцы и так набирают силу; вставание не длиннее. На вставаниях стенда, которые начинаются по записи, она смягчает первые 0,6 с (33 м/с² вместо 43), а за 1,2 с рывок тот же (51 вместо 50): она скорее сдвигает его позже, чем убирает. <b>Вторая проба</b> (ленты 4–6) — то, что записано в плане L6: тело собирается так же по частям, но за 1,2 с, и запись всё это время ждёт. Рывок за всё начало примерно вдвое меньше: кисть 28 м/с² вместо 50 и 1,2 м/с вместо 2,6; стопа 17 м/с² вместо 44 и 0,8 м/с вместо 2,2. Но не с живота (лента 5): там кисть по-прежнему разгоняется до 5,3 м/с (сейчас 5,4), причём внутри самого «собирания», пока запись ещё стоит. Цена: вставание 3,8 с вместо 3,2 (граница 4,2); и включить её одним «да» нельзя: с ней не проходят десять сценариев набора (в основном расписанные по фазам сегодняшнего вставания), а цель плеча в двух вставаниях, где тело держат или бьют, скачет на 139 и 167°, — это отдельный шаг работы. <b>Чего не видно на этих лентах:</b> почти половина вставаний на стенде (71 из 154) начинается с переката, а его начало резче более чем вдвое (кисть 123 м/с² и 3,3 м/с), и пробы его почти не задевают; начало переката — следующий шаг и большая половина рывка. Стенд вставаний на шести наборах падений для обеих проб: встают 300 из 300; с первой попытки 285 (первая) и 283 (вторая) при 284 сейчас; брошено 4–6% (первая) и 5–7% (вторая) попыток при 6–7% сейчас, граница 10%; во второй по одной позе держится 2,98 с на каждой тройке наборов, сейчас — на одной из двух. Под нажимом 300 Н в обеих встают 95 из 150, как сейчас. {holds} Чего нет ни в одной пробе: начала с бока и переката (отдельный шаг), жёсткого ограничения скорости каждой кисти и стопы.</p>
<nav>{links}</nav>
</header>
{sections}
</main>'''.format(style=style, links=''.join(links), sections=''.join(sections), holds=esc(HOLDS))
path = os.path.join(OUT, 'living_body_l6.html')
open(path, 'w', encoding='utf-8').write(page)
print('written', path, round(os.path.getsize(path) / 1e6, 2), 'MB')
