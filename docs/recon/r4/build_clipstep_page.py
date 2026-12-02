"""The page of decision 243's first trial: today's step forward and the step from a recorded walk. Saved/Recon/r4/clipstep_page.html.
   python -I docs/recon/r4/build_clipstep_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'clipstep_page.html')
NL = chr(10)
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаг из записи</title>')

FILMS = [
    ('r4_clipstep_quarter', 'Шаг вперёд: сейчас (слева) и по записи (справа), вид спереди-сбоку',
     'Слева сегодняшний шаг на 58 см: выпад с выставленной ногой. Справа тело ведёт запись настоящего человека: начало ходьбы с левой ноги, '
     'склеенное с остановкой. Два шага, вторая нога приставляется, тело стоит.'),
    ('r4_clipstep_side', 'То же сбоку', 'Видно, как корпус наклоняется вперёд при переносе веса и выпрямляется в остановке, а руки качаются в такт шагам.'),
]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Шаг из записи</h1>',
             '<section class="lead"><p>Первая проба варианта 2: шаг из записанного движения человека (клипы ходьбы из образца Epic). '
             'Как во вставании, запись — цель для мышц, а мягкие пружины с лимитом ведут тело туда, где по записи находится каждая его часть. '
             'Тело остаётся физическим: его можно толкнуть в любой момент.</p>'
             '<p>Это ещё проба, не готовая функция. Сейчас есть только шаг вперёд с левой ноги, а запись выбрана вручную. Если вид годится, дальше: '
             'шаги во все стороны любой ногой, длина шага по просьбе, удар во время шага отбирает ведение у пружин, '
             'а потом спотыкания после толчков из таких же записей.</p></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Шаг по записи выглядит как шаг человека? Строить на этом шаги?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
