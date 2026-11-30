# Builds the page of L5's first trial (the fall onto the hands): the seven falls of 29 November, each a film of two halves,
# today's body and the trial (R3's catch with arms four times as stiff under a person's torque cap: tuning only), what each
# half did, read from its run, where to look, and one question a film. Each video is embedded as a data URI. The page's
# styles are those of the L3 page (build_l3_page.py).
#   python -I docs\recon\living\make_l5_pairs.py "<tuning>" c1; make_pairs.py ...; film.ps1 -Films ...; make_pairs.py ... join
#   python -I docs\recon\living\build_l5_page.py   -> Saved\Recon\living\l5\page\living_body_l5.html
import base64, html, json, os, re

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l5')
PAIRS_DIR = os.path.join(HERE, 'c1')
OUT = os.path.join(HERE, 'page')
os.makedirs(OUT, exist_ok=True)

# group, pair, title, where to look, the question
FILMS = [
    ('Толчок двумя руками в грудь', 'hand_090', 'Вперёд',
     'На руки в полёте и на момент, когда ладони встречают пол; на локти; на голову.',
     'Так тело смягчает падение вперёд руками? Локти выглядят естественно, без «перелома»?'),
    ('Толчок двумя руками в грудь', 'hand_045', 'Вперёд и влево',
     'На руки в полёте и на то, как тело остаётся на предплечьях с поднятой головой.',
     'Падение наискось стало естественнее?'),
    ('Толчок двумя руками в грудь', 'hand_135', 'Вперёд и вправо',
     'То же, что в прошлой ленте, в другую сторону.',
     'И в эту сторону тоже?'),
    ('Удар 200 Н·с в грудь', 'blow_000', 'Вбок, влево',
     'На нижнюю руку: тянется ли она к полу раньше, чем на него ложится туловище. Разворота грудью к полу и второй руки в этой пробе ещё нет.',
     'Видна ли попытка смягчить падение вбок рукой? Чего не хватает в первую очередь: разворота к полу или второй руки?'),
    ('Удар 200 Н·с в грудь', 'blow_180', 'Вбок, вправо',
     'То же, что в прошлой ленте, в другую сторону.',
     'И в эту сторону так же?'),
    ('Удар 200 Н·с в грудь', 'blow_045', 'Вперёд и влево',
     'На руки и на голову в конце падения.',
     'Так лучше, чем сейчас?'),
    ('Удар 200 Н·с в грудь', 'blow_135', 'Вперёд и вправо',
     'То же, что в прошлой ленте, в другую сторону.',
     'И в эту сторону?'),
    ('Вторая проба для падения вбок: руки с момента потери равновесия и разворот к полу', 'c3:blow_000', 'Вбок, влево',
     'На то, что руки начинают тянуться, пока тело ещё стоит на ногах (за 0,4 с до того, как падение названо падением), и на разворот грудью к полу: тело приходит на обе руки и ложится на живот. Вторая кисть на полу через 0,07 с после таза (в первой пробе через 0,29 с). Эти же настройки ухудшают падение вперёд от толчка (голова 2,7 м/с вместо 1,1), поэтому это отдельная проба, а не замена первой.',
     'Разворот и вторая рука — в ту сторону, о которой вы говорили («развернуться, чтобы упасть на живот и на обе руки»)?'),
    ('Вторая проба для падения вбок: руки с момента потери равновесия и разворот к полу', 'c3:blow_180', 'Вбок, вправо',
     'То же, что в прошлой ленте, в другую сторону.',
     'И в эту сторону так же?'),
]
ANSWERS = {}


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


def tag_of(pair):
    # (the set's folder under Saved\Recon\living\l5, the pair's name): "blow_000" is of the first trial, "c3:blow_000" of the set c3.
    which, name = pair.split(':') if ':' in pair else ('c1', pair)
    return which, 'l5_%s_%s' % (which, name)


def told(tag):
    # What a half did, from its run: when each hand, the trunk and the head met the floor after the fall was called.
    m = json.load(open(os.path.join(REPO, 'Saved', 'Films', tag, 'metrics.json'), encoding='utf-8-sig'))
    fall = m['control']['fall']
    start = fall['started_t']
    first = {}
    for touch in fall.get('touches', []):
        first.setdefault(touch['bone'], touch)
    hands = sorted(first[b]['t'] - start for b in ('hand_l', 'hand_r') if b in first)
    trunk = [first[b]['t'] - start for b in ('spine_04', 'spine_02', 'pelvis') if b in first]
    parts = []
    if hands:
        parts.append('кисти на полу через ' + ' и '.join(('%.2f' % h).replace('.', ',') for h in hands) + ' с после начала падения')
    if trunk:
        parts.append('туловище через ' + ('%.2f' % min(trunk)).replace('.', ',') + ' с')
    if 'head' in first:
        speed = first['head'].get('down_mps') or 0.0
        parts.append('голова встречает пол на скорости ' + ('%.1f' % speed).replace('.', ',') + ' м/с вниз')
    else:
        parts.append('голова пола не касается')
    if '_c3_' in tag:
        # The second trial's arms come out before the fall is called, and a run counts the energy only from then: its
        # figure (1 to 2 J) is not the first trial's measure, so it is not printed beside it.
        parts.append('энергию этой пробы с первой сравнить нельзя: прогон считает её только с момента, когда падение объявлено, а руки здесь выходят раньше')
    else:
        parts.append('мышцы добавили телу ' + ('%.0f' % (m['energy'].get('max_gain_j') or 0.0)) + ' Дж')
    text = '; '.join(parts)
    return text[0].upper() + text[1:] + '.'


style = re.search(r'<style>\n(.*?)</style>', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_l3_page.py'), encoding='utf-8').read(), re.S).group(1)
style = style.replace('{{', '{').replace('}}', '}')

sections, links, number = [], [], 0
groups = []
for film in FILMS:
    if film[0] not in groups:
        groups.append(film[0])
for index, group in enumerate(groups, 1):
    cards = []
    for g, pair, title, look, ask in FILMS:
        if g != group:
            continue
        number += 1
        said = ANSWERS.get(pair)
        closing = ('<p class="said"><span>Ваш ответ</span> {}</p>'.format(esc(said)) if said
                   else '<p class="ask"><span class="open">Ждёт вашего взгляда</span> {}</p>'.format(esc(ask)))
        cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Сейчас</dt><dd>{now}</dd></div><div><dt>Проба</dt><dd>{trial}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
{closing}</figcaption></figure>'''.format(n=number, src=data_uri(os.path.join(HERE, tag_of(pair)[0], tag_of(pair)[1] + '.mp4')), title=esc(title),
                                         now=esc(told(tag_of(pair)[1] + '_a')), trial=esc(told(tag_of(pair)[1] + '_b')), look=esc(look), closing=closing))
    sections.append('<section id="g{i}"><h2>{title}</h2><div class="grid">{cards}</div></section>'.format(i=index, title=esc(group), cards=''.join(cards)))
    links.append('<a href="#g{i}">{title}</a>'.format(i=index, title=esc(group)))

page = '''<title>Живое тело, L5</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
{style}</style>
<main>
<header>
<h1>Живое тело, L5</h1>
<p class="lede">Падение на руки: первая проба и, для падения вбок, вторая (ленты 8 и 9). Семь падений, о которых вы говорили 29 ноября, каждое лентой из двух половин: слева тело как сейчас, справа проба; подписи СЕЙЧАС и ПРОБА стоят в кадре. Толчок или удар приходит на третьей секунде. Под каждой лентой написано, что произошло в каждой половине (цифры прочитаны из тех же прогонов), куда смотреть и один вопрос.</p>
<p class="note">Ничего из этого не включено, и нового кода в пробе нет: это уже написанная ловля (руки ставятся туда, где будет пол, шея держит голову), о которой вы сказали, что падения почти не отличаются, и проба с жёсткими руками, о которой вы сказали «уже лучше», но «локти ломаются». Здесь между ними: руки в полёте вчетверо жёстче сегодняшних, а момент в их суставах ограничен примерно человеческим (0,4 от сегодняшнего предела). По всем шестнадцати нокдаунам: голова ударяется о пол в 9% падений от толчка руками вместо 55% и идёт к полу на 1,1 м/с вместо 4,2 (граница 2,0); рука или предплечье встречает пол раньше туловища во всех падениях вперёд и вбок; мышцы добавляют телу от 3 до 42 Дж (граница 40: четыре падения из одиннадцати от толчка руками чуть выше неё, 40–42; на семи падениях этой страницы от 20 до 40; сейчас от 0 до 32). Вставание на трёх наборах: 150 из 150, с первой попытки 139 (сейчас 143). Это цифры на тех толчках и ударах, на которых проба подобрана (толчок 4 м/с, удар 200 Н·с). На более сильных и слабых проба помогает, но границы не держит: при толчке 5 и 6 м/с в одном падении из шести голова всё ещё приходит в пол на 5 м/с, а мышцы добавляют 44–58 Дж; при ударах 150–300 Н·с голова ударяется в 6 падениях из 21 вместо 13. То есть это начало L5, а не его ответ. Чего в пробе нет и что остаётся за L5: разворот грудью к полу при падении вбок и вторая рука, плоская ладонь на полу, руки на столешнице.</p>
<nav>{links}</nav>
</header>
{sections}
</main>'''.format(style=style, links=''.join(links), sections=''.join(sections))

out = os.path.join(OUT, 'living_body_l5.html')
with open(out, 'w', encoding='utf-8') as f:
    f.write(page)
print('written', out, round(os.path.getsize(out) / 1e6, 2), 'MB')
