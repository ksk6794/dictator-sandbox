# Builds the page of the audit's films: each video embedded as a data URI, by criterion, with what was measured.
# python -I build_page.py  ->  natural_body_audit.html beside this file
import base64, html, json, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
# What these scripts write goes under Saved, which is not in git (docs/recon keeps the scripts only).
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
os.makedirs(HERE, exist_ok=True)

FILMS = os.path.join(REPO, 'Saved', 'Films')
index = json.load(open(os.path.join(HERE, 'audit_scenarios', 'index.json'), encoding='utf-8'))
measures = json.load(open(os.path.join(HERE, 'measures.json'), encoding='utf-8'))
# The stance again at 30 pictures a second, from the front and the side (the first film has 10 a second).
index[1:1] = [
    {"tag": "au_stand_front", "group": "stand", "title": "Стойка спереди, 8 секунд, 30 кадров в секунду", "note": "1.1, 1.2, 1.9, 0.6", "camera": "front", "from_s": 3.0, "span_s": 8, "tune": ""},
    {"tag": "au_stand_side", "group": "stand", "title": "Стойка сбоку, 8 секунд, 30 кадров в секунду", "note": "1.1, 1.2, 1.9, 0.6", "camera": "side", "from_s": 3.0, "span_s": 8, "tune": ""},
]


def esc(text):
    return html.escape(str(text), quote=True)


def num(value, digits=2):
    if value is None:
        return '—'
    text = ('{:.' + str(digits) + 'f}').format(value)
    return text.replace('.', ',')


WAYS = {0: 'влево', 45: 'вперёд и влево', 90: 'вперёд', 135: 'вперёд и вправо', 180: 'вправо', 225: 'назад и вправо', 270: 'назад', 315: 'назад и влево'}
BONES = {'pelvis': 'таз', 'spine_02': 'поясница', 'spine_04': 'грудь', 'head': 'голова', 'hand_l': 'левая кисть', 'hand_r': 'правая кисть', 'lowerarm_l': 'левое предплечье',
         'lowerarm_r': 'правое предплечье', 'upperarm_l': 'левое плечо', 'upperarm_r': 'правое плечо', 'clavicle_l': 'левая ключица', 'clavicle_r': 'правая ключица'}
CAMERAS = {'side': 'сбоку', 'front': 'спереди', 'quarter': 'в три четверти', 'back': 'сзади'}

FACTS = {
    'au_stand': 'Стопы за 10 с не сдвинулись (0,02 см). Колени 0,8°, локти 14 и 16°. Кисти стоят зеркально, в 25,2 см по обе стороны таза. На левой ноге 0,47 веса (от 0,42 до 0,52), с ноги на ногу вес не переходит. Кисть ходит на 5 см, голова на 4 см, таз на 1 см.',
    'au_stand_front': 'Тот же прогон, что на первой ленте, снят плавно. Спереди видно, одинаковы ли руки и ноги и переходит ли вес.',
    'au_stand_side': 'Тот же прогон сбоку: видно колени, наклон туловища и ход головы и кистей.',
    'au_hit_face_20': 'Голова трогается через 0,011 с, грудь через 0,056 с, таз через 0,111 с. Голова уходит на 20,6 см, на 13 см дальше груди. Рука поднимается к лицу, голова поворачивается к удару. Без шага.',
    'au_hit_jaw_20': 'Голова уходит вбок на 15,1 см, на 11,3 см дальше груди. Рука к лицу и взгляд есть. Без шага.',
    'au_hit_nape_20': 'Голова кивает вперёд на 19,5 см, на 12,6 см дальше груди. Рука к затылку не идёт (в коде удар сзади исключён). Взгляд есть. Без шага.',
    'au_hit_chest_30': 'Таз уходит на 9 см, грудь на 16 см, голова на 29 см: тело отклоняется от стоп целиком. Голова трогается на один кадр позже груди (0,011 с), кисть на 0,045 с позже. Рука вылетает вперёд на 31° и возвращается около 3 с без единого качания. Без шага.',
    'au_hit_chest_80': 'Грудь уходит на 32,5 см, голова на 51 см. Стопа отрывается через 0,033 с после удара, два спасительных шага. Кисть сдвигается только через 0,27 с.',
    'au_hit_belly_50': 'Сгибается: через 0,78 с голова на 30 см впереди груди. Обе руки идут к животу. Колени сгибаются до 50–55°. Два спасительных шага, не падает.',
    'au_hit_side_40': 'Таз, грудь и голова уходят вместе на 9–12 см: тело качается целиком и в боку не гнётся. Из ответов только общее вздрагивание и взгляд. Без шага.',
    'au_hit_back_40': 'Грудь уходит вперёд на 17,7 см, голова на 28,5 см. Прогиба нет, руки за спину нет, шага нет. Взгляд есть, но шеи хватает на 35°.',
    'au_hit_kidney_40': 'Поясница уходит на 8,9 см, грудь на 12,2 см, голова на 23,1 см. Без шага. Только общее вздрагивание и взгляд.',
    'au_hit_groin_50': 'Тот же ответ, что на удар в живот: согнулся (голова на 30 см впереди груди), обе руки у места удара, колени до 44–54°, два шага. Колени не сводятся.',
    'au_hit_shoulder_20': 'Плечо уходит на 11 см, грудь разворачивается на 4,7° через 0,09 с и возвращается. Вторая рука за плечо не берётся.',
    'au_hit_forearm_10': 'Предплечье отлетает на 17 см, таз сдвигается на 1,3 см. Отдёргивания нет: рука возвращается в позу стойки.',
    'au_hit_hand_5': 'Кисть отлетает на 20,5 см, тело на 0,4 см. 5 Н·с за 0,05 с тело ударом не считает: ни вздрагивания, ни взгляда.',
    'au_hit_thigh_front_60': 'Таз уходит назад на 13,8 см, колени сгибаются до 30 и 55°, два спасительных шага. Нога не подламывается, тело не бережёт её после.',
    'au_hit_thigh_side_60': 'Таз уходит вбок на 15 см. Шаг начинается только через 0,79 с.',
    'au_hit_thigh_back_40': 'Колено сгибается на 7°. Тело стоит без шага.',
    'au_kick_knee_back': 'Колено сгибается на 17,5°, таз опускается на 1,8 см. Тело разворачивается на 25° и остаётся повёрнутым. Один шаг. Не проседает и на колено не падает.',
    'au_kick_ankle_side': 'Стопу уносит на 26 см, и всё тело сдвигается вслед на те же 26–27 см. Один спасительный шаг. Не падает.',
    'au_kick_ankle_back': 'Стопу уносит вперёд на 48 см, таз опускается на 10 см, колени до 50–58°. Два спасительных шага. Не падает.',
    'au_kick_shin_front': 'Девять шагов, из них восемь спасительных. Колени до 85°, таз на 17 см ниже. Через 4 с после удара тело ещё пошатывается в широком выпаде.',
    'au_knockdown_head_front': 'Первой пола касается голова, через 0,67 с после начала падения, на 4,73 м/с. Кисть касается только через 1,74 с. Таз приходит на 2,79 м/с. Тело прогибается назад на согнутых ногах, а не оседает.',
    'au_knockdown_head_side': 'Первым касается таз (2,17 м/с), голова бьётся на 3,88 м/с, кисти пола не касаются. Покой через 3,2 с.',
    'au_lying_long': 'Неподвижно 7,1 с подряд, до конца ленты. Колени 97 и 97°, локти 35 и 35°, бёдра 46 и 46°: поза зеркальна до градуса. Колени на высоте 42 см, запястья на 15 см. После первой секунды кисти сползают на 4 см, голова на 1 см, грудь не движется.',
    'au_lying_poke': '4 Н·с в предплечье: сдвиг на 3,3 см, обратно рука не вернулась. 6 Н·с в голову: голова повернулась на 12° и легла обратно. 15 Н·с в голень: тело отметило удар, но ни одна цель мышц не изменилась. Взгляда и укрытия нет.',
    'au_lying_lift_arm': 'Рука взята за предплечье и поднята на 34 см, локоть при этом выпрямился. Отпущенная, она опустилась за 0,33 с (свободно падала бы 0,26 с) и шла не быстрее 1,3 м/с (свободно было бы 2,5 м/с).',
    'au_lying_near': 'Игрок подходит на 43 см и стоит 9 с. Тело не начинает вставать 9,7 с, голова поворачивается за игроком на 36°. Неподвижно при этом 8,2 с подряд. Встаёт, когда игрок уходит.',
    'au_getup_back': 'Лежит 1,6 с: кисти сползают на 4 см, голова на 2 см, больше ничего. Голова поднимается первой, через 0,94 с от начала подъёма; грудь через 1,14 с, таз через 1,41 с. Подъём 3,2 с, мир тянет в среднем с 1,11 веса. После стойки шаг на 27 см, покой ещё через 1,6 с.',
    'au_getup_front': 'Лежит 2,0 с. Голова поднимается первой, через 0,30 с; таз через 1,50 с, грудь через 1,53 с. Подъём 3,2 с, мир тянет с 1,08 веса. После стойки шаг на 14 см.',
    'au_getup_side': 'Лежит 1,6 с. Сначала перекат: грудь через 0,38 с, таз через 0,41 с, голова через 0,54 с. Подъём 2,4 с, мир тянет с 1,25 веса. После стойки шаг на 14 см.',
    'au_getup_hit': '15 Н·с в голову на подъёме: попытка брошена, обе руки у головы через 0,44 с, голова идёт вниз на 1,36 м/с.',
    'au_belly_punch': 'Кулак приносит в живот 78,6 Н·с. Тело сгибается, руки в 9,7 см от места удара, четыре спасительных шага, не падает.',
    'au_belly_kick': 'Удар ногой приносит 119,6 Н·с. Тело сгибается, падает и на полу сворачивается, закрывая туловище.',
    'au_cover_head': '15 Н·с в голову лёжа: обе руки у головы через 0,52 с.',
    'au_cover_trunk': '50 Н·с в туловище лёжа: одна рука через 0,52 с, обе через 0,43 с, в 3 см от места.',
    'au_cover_groin': '50 Н·с в пах лёжа: обе руки через 0,47 с, в 8,8 см от места.',
    'au_cover_legs': '50 Н·с в ногу лёжа: одна рука через 0,17 с в 5 см от места, вторая до ноги не доходит (19 см).',
    'au_guard_hover': 'С включёнными взглядом, предвидением и защитой. Рука зависает у лица: поднимается одно предплечье (C36 просит оба). Взгляд отстаёт на 16,5° и упирается в предел шеи.',
    'au_guard_fast': 'С включёнными взглядом, предвидением и защитой. Тело напрягается за 0,08 с до касания (у людей 65–145 мс). Рука в защиту не поднимается.',
}


def fall_fact(tag):
    row = measures['falls'].get(tag, {})
    if not row.get('fell'):
        return 'Не упало: устояло с шагами.'
    parts = ['Падение начинается через {} с после {}'.format(num(row['fall_after_hit_s']), 'касания рук' if '_hand_' in tag else 'удара')]
    parts.append('первым пола касается {} через {} с'.format(BONES.get(row['first_touch'], row['first_touch']), num(row['first_touch_after_hit_s'])))
    if row.get('pelvis_mps'):
        parts.append('таз приходит на {} м/с'.format(num(row['pelvis_mps'])))
    if row.get('head_struck'):
        parts.append('голова бьётся на {} м/с'.format(num(row['head_mps'])))
    elif row.get('head_mps') is not None:
        parts.append('голова ложится на {} м/с'.format(num(row['head_mps'])))
    else:
        parts.append('голова пола не касается')
    knees = row['knee_at_trunk_touch']
    parts.append('колени у пола {:.0f} и {:.0f}°'.format(knees[0], knees[1]))
    end = row['end_knee']
    parts.append('лежит с коленями {:.0f} и {:.0f}°'.format(end[0], end[1]))
    return '. '.join(p[0].upper() + p[1:] for p in ['; '.join(parts)]) + '.'


SECTIONS = [
    ('stand', '1. Стойка', 'Поза стойки зеркальна, колени прямые, вес с ноги на ногу не переходит. Стопы не скользят. Покачивание идёт от записанного клипа.', ['stand']),
    ('hits', '2. Удары по местам', 'Удары заданы импульсом в центр масс части тела; по конечностям он приложен за 0,05 с, четыре последних удара нанесены ногой игрока. Свои ответы есть только у головы спереди и сбоку, у живота и у паха. На удар в бок, спину, поясницу, затылок и плечо тело отвечает общим вздрагиванием и взглядом. Удар под колено и подсечки тело выстаивает.', ['hits']),
    ('falls', '3. Падения', 'Восемь направлений от удара 200 Н·с в грудь, восемь от толчка двумя руками на 4 м/с и два нокдауна в голову. Назад тело складывает колени до 90°, таз приходит в пол на 3,2–3,3 м/с от удара и на 2,1–3,3 м/с от рук (у людей 2,45–2,95). Вперёд от рук голова бьётся об пол на 3,9–4,2 м/с во всех трёх падениях. В нокдауне голова приходит в пол на 3,9–4,7 м/с.', ['falls_blow', 'falls_hand', 'falls_head']),
    ('getup', '4. Подъём', 'Перед подъёмом тело лежит 1,6–2,0 с и только оседает. Со спины и с живота голова поднимается первой. Подъём занимает 2,4–3,2 с и кончается одним поправляющим шагом. Тянет тело вверх мир: в среднем 1,1–1,25 веса.', ['getup']),
    ('protect', '5. Защита', 'После удара тело закрывает голову, туловище и пах за 0,4–0,5 с. Взгляд, предвидение и защита руками в файлах выключены; в двух последних лентах они включены настройкой.', ['protect']),
    ('lying', '6. Как лежит', 'Тело лежит в позе своего падения, зеркально и неподвижно. На слабые касания не отвечает. Поднятая и отпущенная рука опускается с торможением.', ['lying']),
]
SUBHEADS = {'falls_blow': 'От удара 200 Н·с в грудь', 'falls_hand': 'От толчка двумя руками', 'falls_head': 'Нокдаун: 50 Н·с в голову'}

FINDINGS = [
    ('Нокдаун', 'Голова приходит в пол на 3,9–4,7 м/с, при ударе в лицо она касается пола первой. Тело при этом не обмякает.'),
    ('Толчок вперёд', 'Во всех трёх падениях от рук вперёд голова бьётся об пол на 3,9–4,2 м/с, хотя кисть касается первой.'),
    ('Лежание', '7,1 с подряд без движения. Поза зеркальна до градуса, колени подняты на 42 см.'),
    ('Ноги', 'Удар под колено сгибает его на 7–18°, подсечки дают один-два шага. После удара в голень тело шагает восемь раз и через 4 с ещё не стоит ровно.'),
    ('Места без ответа', 'Бок, спина, поясница, затылок, плечо, предплечье: только общее вздрагивание и взгляд.'),
    ('Руки', 'Рука после толчка вылетает на 31° и возвращается около 3 с без качания. Маятника нет.'),
]
WORKS = [
    'Голова на шее уходит первой и на 11–13 см дальше груди; кисть запаздывает на 0,05–0,27 с.',
    'Удар мимо оси разворачивает грудь (4,7° от 20 Н·с в плечо), и она возвращается.',
    'От удара в живот и в пах тело сгибается с руками у места и шагает, не падая.',
    'Со спины и с живота голова поднимается первой; подъём кончается поправляющим шагом.',
    'Поднятая рука падает с торможением: 0,33 с против 0,26 с свободного падения.',
    'Стопы в стойке не скользят: 0,02 см за 10 с.',
    'С включённым предвидением тело напрягается за 0,08 с до касания.',
]


def video(tag):
    path = os.path.join(FILMS, tag, 'film.mp4')
    data = base64.b64encode(open(path, 'rb').read()).decode('ascii')
    return '<video controls muted loop playsinline preload="metadata" src="data:video/mp4;base64,{}"></video>'.format(data)


def card(entry):
    tag = entry['tag']
    title = entry['title']
    if tag.startswith('au_fall_'):
        angle = int(tag[-3:])
        title = 'Падает ' + WAYS[angle]
        fact = fall_fact(tag)
    else:
        fact = FACTS.get(tag, '')
    meta = 'Критерии: {} · камера {} · с {} с, {} с'.format(entry['note'], CAMERAS.get(entry['camera'], entry['camera']), num(entry['from_s'], 1), num(entry['span_s'], 1))
    if entry.get('tune'):
        meta += ' · настройка: ' + entry['tune']
    return '''<figure class="card">{video}
<figcaption><h4>{title}</h4><p class="fact">{fact}</p><p class="meta">{meta}</p><p class="meta path">Saved\\Films\\{tag}\\film.mp4</p></figcaption></figure>'''.format(
        video=video(tag), title=esc(title), fact=esc(fact), meta=esc(meta), tag=esc(tag))


blocks = []
nav = []
count = 0
for anchor, heading, lede, groups in SECTIONS:
    nav.append('<a href="#{}">{}</a>'.format(anchor, esc(heading)))
    inner = []
    for group in groups:
        entries = [e for e in index if e['group'] == group]
        count += len(entries)
        if group in SUBHEADS:
            inner.append('<h3>{}</h3>'.format(esc(SUBHEADS[group])))
        inner.append('<div class="grid">{}</div>'.format(''.join(card(e) for e in entries)))
    blocks.append('<section id="{}"><h2>{}</h2><p class="lede">{}</p>{}</section>'.format(anchor, esc(heading), esc(lede), ''.join(inner)))

r3 = json.load(open(os.path.join(HERE, 'r3.json'), encoding='utf-8'))
R3_TITLES = {'r3_hand_045': 'От толчка руками, вперёд и влево', 'r3_hand_090': 'От толчка руками, вперёд', 'r3_hand_135': 'От толчка руками, вперёд и вправо',
             'r3_blow_000': 'От удара, влево', 'r3_blow_045': 'От удара, вперёд и влево', 'r3_blow_135': 'От удара, вперёд и вправо', 'r3_blow_180': 'От удара, вправо'}


def head_words(row):
    if row.get('head_struck'):
        return 'голова бьётся об пол на {} м/с'.format(num(row['head_mps']))
    if row.get('head_mps') is not None:
        return 'голова ложится на {} м/с'.format(num(row['head_mps']))
    return 'голова пола не касается'


def pair_card(name, item):
    tags = list(item['variants'].keys())
    now, on = item['variants'][tags[0]], item['variants'][tags[1]]
    data = base64.b64encode(open(item['video'], 'rb').read()).decode('ascii')
    def side(row):
        elbows = row.get('elbows_at_hand_touch') or [None, None]
        return '{}; кисть касается пола на {} м/с, локти в этот момент согнуты на {} и {}°'.format(head_words(row), num(row.get('hand_mps')), elbows[0], elbows[1])
    fact = 'Слева как сейчас: {}. Справа с ловлей: {}.'.format(side(now), side(on))
    return '''<figure class="card"><video class="pair" controls muted loop playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
<figcaption><h4>{title}</h4><p class="fact">{fact}</p><p class="meta">Критерии: 3.4, 3.5, C14–C16 · настройка справа: fall.catch=1, fall.arm_curve=1, fall.head=1, fall.palms=1</p></figcaption></figure>'''.format(
        data=data, title=esc(R3_TITLES[name]), fact=esc(fact))


r3_block = '<section id="catch"><h2>3б. Те же падения с ловлей пола руками</h2><p class="lede">{}</p><div class="grid wide">{}</div></section>'.format(
    esc('Эта часть уже построена и выключена в файлах (R3, решение 58). Слева тело как сейчас, справа то же падение с включённой ловлей: руки ставятся туда, где будет пол, шея держит голову. В шести падениях из семи голова перестаёт биться об пол. В прямом падении вперёд от рук руки вытягиваются прямо, и голова бьётся сильнее. Поворот тела к полу тоже построен, но в этих падениях он не включился: ленты с ним совпали с правыми до кадра.'),
    ''.join(pair_card(name, item) for name, item in r3.items()))
blocks.insert(3, r3_block)
probe = json.load(open(os.path.join(HERE, 'probe.json'), encoding='utf-8'))
probe_cards = ''.join('''<figure class="card"><video class="pair" controls muted loop playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
<figcaption><h4>{title}</h4><p class="fact">{fact}</p><p class="meta">Критерии: 3.4, 3.5 · справа: ловля, руки на время ловли в 8 раз жёстче, рука согнута сильнее (catch_reach 0,75)</p></figcaption></figure>'''.format(
    data=base64.b64encode(open(item['video'], 'rb').read()).decode('ascii'), title=esc(item['title']), fact=esc(item['fact'])) for item in probe)
blocks.insert(4, '<section id="probe"><h2>3в. Проба: руки, которые держат</h2><p class="lede">{}</p><div class="grid wide">{}</div></section>'.format(
    esc('Грубая проба одной настройкой, без кода. В построенной ловле руки работают с жёсткостью расслабленной руки (40 Н·м/рад) и туловище не удерживают. Здесь они на время ловли в восемь раз жёстче. Это не готовое поведение: мышцы при этом добавляют телу 70–110 Дж при пределе 40. Вопрос только один: та ли это картина.'), probe_cards))
nav.insert(4, '<a href="#probe">3в. Проба</a>')
nav.insert(3, '<a href="#catch">3б. С ловлей пола</a>')

breath_card = '''<figure class="card"><video class="pair" controls muted loop playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
<figcaption><h4>{title}</h4><p class="fact">{fact}</p><p class="meta">Критерии: 6.4, C18 · настройка справа: behaviour.breath=1, breath_after_s=1,0 · с 4,5 с, 8 с</p></figcaption></figure>'''.format(
    data=base64.b64encode(open(os.path.join(HERE, 'pairs', 'breath.mp4'), 'rb').read()).decode('ascii'), title=esc('Лежит: слева как сейчас, справа с дыханием'),
    fact=esc('Дыхание построено и выключено в файлах. Слева тело неподвижно 7,1 с подряд. Справа оно дышит: 28 раз в минуту сразу после падения, с затуханием к 15; неподвижных отрезков нет.'))
for i, block in enumerate(blocks):
    if block.startswith('<section id="lying">'):
        blocks[i] = block.replace('</section>', '<div class="grid wide">' + breath_card + '</div></section>')

step_card = '''<figure class="card"><video class="pair" controls muted loop playsinline preload="metadata" src="data:video/mp4;base64,{data}"></video>
<figcaption><h4>{title}</h4><p class="fact">{fact}</p></figcaption></figure>'''.format(
    data=base64.b64encode(open(os.path.join(HERE, 'pairs', 'step30.mp4'), 'rb').read()).decode('ascii'), title=esc('Толчок в грудь 30 Н·с: слева как сейчас, справа проба'),
    fact=esc('Слева тело отклоняется назад и возвращается на место без шага. Справа оно отвечает на толчок чуть позже, как человек, и поэтому делает два шага назад.'))
for i, block in enumerate(blocks):
    if block.startswith('<section id="hits">'):
        blocks.insert(i + 1, '<section id="base"><h2>2б. Шаг назад от толчка в грудь</h2><p class="lede">{}</p><div class="grid one">{}</div></section>'.format(
            esc('Одна лента, две половины. Нужен один ответ: правая половина выглядит естественнее левой или нет.'), step_card))
        nav.insert(i + 1, '<a href="#base">2б. Шаг назад</a>')
        break

findings = ''.join('<div class="kv"><dt>{}</dt><dd>{}</dd></div>'.format(esc(k), esc(v)) for k, v in FINDINGS)
works = ''.join('<li>{}</li>'.format(esc(x)) for x in WORKS)

page = '''<title>Аудит естественного тела</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
/* Layout: a summary, then one section a group of criteria, each a grid of films with what was measured under the picture. */
:root {{ --bg:#f4f5f3; --surface:#ffffff; --fg:#1c2421; --muted:#5d6a64; --line:#d8ded9; --accent:#1f6f8b;
  --display:"Manrope","Inter",system-ui,sans-serif; --body:"Inter",system-ui,-apple-system,"Segoe UI",sans-serif; }}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }} }}
:root[data-theme="dark"] {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }}
* {{ box-sizing:border-box; }}
body {{ background:var(--bg); color:var(--fg); font-family:var(--body); font-size:15px; line-height:1.55;
  padding-left:max(16px, env(safe-area-inset-left, 0px)); padding-right:max(16px, env(safe-area-inset-right, 0px)); padding-block:28px 56px; }}
main {{ max-width:1180px; margin:0 auto; display:grid; gap:34px; }}
h1, h2, h3, h4 {{ font-family:var(--display); margin:0; text-wrap:balance; }}
h1 {{ font-size:28px; }} h2 {{ font-size:22px; }} h3 {{ font-size:16px; color:var(--muted); }} h4 {{ font-size:15px; }}
header, section {{ display:grid; gap:14px; min-width:0; }}
.lede {{ color:var(--muted); max-width:72ch; margin:0; }}
nav {{ display:flex; flex-wrap:wrap; gap:8px 16px; font-weight:500; }}
a {{ color:var(--accent); }}
a:focus-visible, video:focus-visible {{ outline:2px solid var(--accent); outline-offset:2px; }}
.summary {{ display:grid; grid-template-columns:repeat(auto-fit, minmax(300px, 1fr)); gap:18px; }}
.panel {{ background:var(--surface); border:1px solid var(--line); border-radius:10px; padding:16px; display:grid; gap:10px; align-content:start; min-width:0; }}
dl {{ margin:0; display:grid; gap:8px; }}
.kv {{ display:grid; grid-template-columns:130px 1fr; gap:10px; }}
dt {{ color:var(--muted); font-size:13px; }} dd {{ margin:0; min-width:0; }}
ul {{ margin:0; padding-left:18px; display:grid; gap:6px; }}
.grid.wide {{ grid-template-columns:repeat(auto-fill, minmax(min(100%, 520px), 1fr)); }}
video.pair {{ aspect-ratio:32/15; }}
video.trio {{ aspect-ratio:48/15; }}
.grid.one {{ grid-template-columns:1fr; }}
.grid {{ display:grid; grid-template-columns:repeat(auto-fill, minmax(300px, 1fr)); gap:16px; }}
.card {{ margin:0; background:var(--surface); border:1px solid var(--line); border-radius:10px; overflow:hidden; display:grid; align-content:start; min-width:0; }}
video {{ width:100%; max-width:100%; display:block; background:#000; aspect-ratio:16/15; object-fit:contain; }}
figcaption {{ padding:12px 14px 14px; display:grid; gap:6px; min-width:0; }}
.fact {{ margin:0; }}
.meta {{ margin:0; font-size:12.5px; color:var(--muted); overflow-wrap:anywhere; }}
.path {{ font-family:ui-monospace, "Cascadia Mono", Consolas, monospace; font-size:11.5px; }}
@media (max-width:520px) {{ .kv {{ grid-template-columns:1fr; gap:2px; }} }}
</style>
<main>
<header>
<h1>Аудит естественного тела</h1>
<p class="lede">{count} лент на коде коммита fb93c07, 29 ноября 2026. Под каждой лентой стоит то, что измерено в том же прогоне, и номера критериев, к которым она относится. Замеры сделаны по положению каждого тела в каждом кадре. Оценка «естественно или нет» остаётся за вами: цифры говорят только, что тело сделало.</p>
<nav>{nav}</nav>
<div class="summary">
<div class="panel"><h3>Что запуск показал нового</h3><dl>{findings}</dl></div>
<div class="panel"><h3>Что подтвердилось как работающее</h3><ul>{works}</ul></div>
</div>
<p class="lede">Свежая карточка, восемь нокдаунов и матрица толчков на этом же коде дали те же цифры, что утром: 6 критериев в пределах, 11 вне, 9 не судятся; матрица 160 из 160. Без меры остались: сползание опор при подъёме, поведение у стены и мебели, начало движения рук в падении (по кадрам оно неотличимо от инерции).</p>
</header>
{blocks}
</main>'''.format(count=count, nav=''.join(nav), findings=findings, works=works, blocks=''.join(blocks))

out = os.path.join(HERE, 'natural_body_audit.html')
with open(out, 'w', encoding='utf-8') as f:
    f.write(page)
print('written', out, round(os.path.getsize(out) / 1e6, 2), 'MB', 'films', count)
missing = [e['tag'] for e in index if not e['tag'].startswith('au_fall_') and e['tag'] not in FACTS]
print('without a fact:', missing)
for tag in ('au_fall_blow_270', 'au_fall_hand_090', 'au_fall_hand_000'):
    print(tag, '->', fall_fact(tag))
