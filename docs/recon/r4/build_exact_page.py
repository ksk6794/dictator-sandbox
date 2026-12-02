"""The page after decision 246: the walk the owner turned back and the walk led to the clip within about a centimetre.
Saved/Recon/r4/exact_page.html.   python -I docs/recon/r4/build_exact_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'exact_page.html')
NL = chr(10)
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаг точно по записи</title>')

FILMS = [
    ('r4_exact_legs', 'Ноги крупно, сбоку',
     'Слева то, что вы отклонили: стопа под весом стоит на носке (наклон до 57°), ноги не держат позу записи. Справа тело ведётся по записи '
     'почти точно: передняя нога встаёт на пятку, опорная стопа стоит плоско и на месте, задняя отталкивается носком.'),
    ('r4_exact_side', 'Всё тело сбоку', 'Два шага, нога приставляется, тело стоит над стопами.'),
    ('r4_exact_quarter', 'Спереди-сбоку', 'Тот же проход с другой стороны.'),
]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Шаг точно по записи</h1>',
             '<section class="lead"><p>После решения 246: тело ведётся по записи спокойной ходьбы почти точно. Таз отстаёт от записи в среднем на 0,7 см, '
             'стопы на 1,4–2,4 см, так что видно движение записанного человека. Перед первым шагом вес сначала уходит на опорную ногу.</p>'
             '<p>Тело при этом остаётся физическим, но во время шага его во многом несёт ведение: '
             'это и есть цена решения 245. Удар во время шага ещё не отбирает ведение, это следующий шаг. Ничего не включено.</p></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Справа это уже шаг человека, ноги идут вместе с телом?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
