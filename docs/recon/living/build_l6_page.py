# Builds the page of L6's first trial (the get-up's start crossed part by part, getup.start_order): three get-ups, each a film
# of two halves, today's start and the trial's, what each half did, read from its run, where to look, and one question a film.
# Each video is embedded as a data URI. The page's styles are those of the L3 page (build_l3_page.py).
#   python -I docs\recon\living\make_pairs.py Saved\Recon\living\l6\pairs.json; film.ps1 -Films ...; make_pairs.py ... join
#   python -I docs\recon\living\build_l6_page.py   -> Saved\Recon\living\l6\page\living_body_l6.html
import base64, html, json, os, re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l6')
OUT = os.path.join(HERE, 'page')
os.makedirs(OUT, exist_ok=True)

# pair, title, where to look, the question
FILMS = [
    ('l6_back', 'Со спины',
     'На руки в первые полсекунды: слева они сразу сгибаются к груди вместе со всем телом, справа сначала собирается туловище, потом руки, потом ноги.',
     'Рывок в начале (ваши слова: «как будто "активируется анимация"») справа ушёл или стал меньше? Или разницы не видно?'),
    ('l6_front', 'С живота',
     'На руки и на ноги в первые полсекунды: слева руки и ноги расходятся разом, справа по очереди.',
     'Так начало вставания с живота выглядит естественнее?'),
    ('l6_side', 'После падения вбок (удар 200 Н·с)',
     'На начало вставания тела, которое после удара сбоку лежит на животе вполоборота: запись берётся не с начала, а с 0,77 с. Проба действует и здесь: кисть в первые 0,3 с проходит 9 см вместо 19.',
     'А здесь разница видна? (Начало с бока, о котором вы сказали «держится на левой руке и ноге», и перекат — отдельный шаг плана, в пробе его нет.)'),
]


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


def told(tag):
    # What a half did, from its run: the first get-up's first second and how long the get-up took.
    m = json.load(open(os.path.join(REPO, 'Saved', 'Films', tag, 'metrics.json'), encoding='utf-8-sig'))
    get_up = m['control']['get_up']
    first = (get_up.get('first_seconds') or [{}])[0]
    took = [e for e in m['control'].get('events', []) if e.get('type') == 'state' and e.get('state') == 'standing' and e.get('previous_state') == 'get_up']
    # (hand_travel_03_cm: the larger of the two hands' displacements, in a straight line, 0.3 s after the get-up began.)
    parts = ['кисть за первые 0,3 с смещается на ' + ('%.0f' % first.get('hand_travel_03_cm', 0.0)) + ' см (большее из двух)',
             'за первую секунду кисть разгоняется до ' + ('%.1f' % first.get('hand_mps', 0.0)).replace('.', ',') + ' м/с, стопа до ' + ('%.1f' % first.get('foot_mps', 0.0)).replace('.', ',') + ' м/с']
    if took:
        parts.append('тело в первый раз стоит через ' + ('%.1f' % (took[0]['t'] - first.get('t', took[0]['t']))).replace('.', ',') + ' с после начала')
    text = '; '.join(parts)
    return text[0].upper() + text[1:] + '.'


style = re.search(r'<style>\n(.*?)</style>', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_l3_page.py'), encoding='utf-8').read(), re.S).group(1)
style = style.replace('{{', '{').replace('}}', '}')

cards = []
for number, (pair, title, look, ask) in enumerate(FILMS, 1):
    cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Сейчас</dt><dd>{now}</dd></div><div><dt>Проба</dt><dd>{trial}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
<p class="ask"><span class="open">Ждёт вашего взгляда</span> {ask}</p></figcaption></figure>'''.format(
        n=number, src=data_uri(os.path.join(HERE, 'pairs', pair + '.mp4')), title=esc(title), now=esc(told(pair + '_a')), trial=esc(told(pair + '_b')),
        look=esc(look), ask=esc(ask)))

page = '''<title>Живое тело, L6</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
{style}</style>
<main>
<header>
<h1>Живое тело, L6</h1>
<p class="lede">Начало вставания: первая проба. Три вставания, каждое лентой из двух половин: слева как сейчас, справа проба; подписи стоят в кадре. Лента начинается за десятую секунды до начала вставания. Под каждой написано, что произошло в каждой половине (цифры прочитаны из тех же прогонов), куда смотреть и один вопрос.</p>
<p class="note">Проба выключена. Сейчас в начале вставания вся поза разом, одной долей за 0,3 с, переходит от того, как тело лежит, к первой позе записи: об этом вы сказали: «сгибает руки под прямым углом на уровне груди и делает это очень резко, рывком… как будто "активируется анимация"» и «расставляет руки и ноги тоже рывком, как будто подгоняет тело под анимацию подъема». В пробе тело собирается по частям, как собирается человек: сначала туловище и голова, затем руки, затем ноги, каждая часть своим переходом; всё вместе за 0,6 с, столько же, сколько мышцы и так набирают силу, поэтому вставание не становится длиннее. На стенде вставаний на шести наборах падений (300 падений): встают 300 из 300, с первой попытки 285 (сейчас 284), брошено 4–6% попыток (сейчас 6–7%, граница 10%); кисть за первые 0,3 с смещается в медиане на 19 см вместо 32 (на наборах 1–3 на 22 вместо 33, на наборах 4–6 на 17 вместо 31). Под нажимом 300 Н встают 95 из 150, как сейчас; одна рука на груди: вырываются 34 из 150 (сейчас 32, граница 20–60); две руки: никто (граница не больше 5), в конце встают 146 вместо 149. Скорость кисти за всю первую секунду проба почти не меняет (2,7 м/с вместо 2,8 на наборах 1–3; 2,3 вместо 2,6 на наборах 4–6): это уже сам подъём по записи. Сам рывок цифрой не измерен: путь кисти за первые 0,3 с меньше отчасти просто потому, что руки начинают позже, так что решают ленты. Чего в пробе нет: начала с бока и переката (отдельный шаг), ограничения скорости каждой кисти и стопы.</p>
</header>
<section id="g1"><h2>Начало вставания: сейчас и по частям</h2><div class="grid">{cards}</div></section>
</main>'''.format(style=style, cards=''.join(cards))
path = os.path.join(OUT, 'living_body_l6.html')
open(path, 'w', encoding='utf-8').write(page)
print('written', path, round(os.path.getsize(path) / 1e6, 2), 'MB')
