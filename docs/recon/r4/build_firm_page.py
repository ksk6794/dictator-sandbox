"""The page of decision 245's first piece: the walk as it was (decision 243's trial) and led firmly. Saved/Recon/r4/firm_page.html.
   python -I docs/recon/r4/build_firm_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'firm_page.html')
NL = chr(10)
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаг по записи</title>')

FILMS = [
    ('r4_firm_quarter', 'Было и стало, вид спереди-сбоку',
     'Слева прошлый шаг по записи (решение 243): пружины держали тело почти на весу, таз проезжал 79 см из 114, '
     'пока ноги несли меньше половины веса. Справа твёрдое ведение по спокойной записи: вес на ногах (без опоры тело проезжает 2 см), '
     'опорная стопа стоит, два шага, нога приставляется, тело стоит.'),
    ('r4_firm_side', 'То же сбоку',
     'Видно, как ноги идут вместе с телом. В первом шаге колени согнуты и корпус наклонён: таз в самой записи опускается на 8 см. '
     'Левая стопа в самом начале ещё сдвигается по полу примерно на 18 см, это я доделаю.'),
]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Шаг по записи, твёрдое ведение</h1>',
             '<section class="lead"><p>Решение 245: тело твёрдо ведётся по записи спокойной ходьбы человека и при этом всё время остаётся физическим. '
             'Ведение тянет тело вдоль пола, а вверх почти не поднимает, так что вес лежит на ногах. Стопа, которая по записи стоит, держится там, '
             'где встала у тела. В начале ведение плавно переходит от позы тела к записи.</p>'
             '<p>Это первый кусок. Удар во время шага ещё не отбирает ведение (это следующий шаг), есть только шаг вперёд с левой ноги, '
             'и ничего не включено: в наборе сценариев всё как было.</p></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Стало похоже на ходьбу человека? Можно идти дальше: удар во время шага отдаёт тело физике?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
