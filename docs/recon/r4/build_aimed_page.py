"""The page of R4's first piece under decision 237: the asked long step, today and with the pelvis carried after the foot
(balance.asked_step_carry 0.7, asked_step_stance_follow 0.2). Saved/Recon/r4/aimed_page.html.
   python -I docs/recon/r4/build_aimed_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'aimed_page.html')
NL = chr(10)
# (The head page's style: one column, a lead, film cards, one question.)
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Длинный шаг</title>')

FILMS = [
    ('r4_step_fwd58', 'Шаг вперёд на 58 см (обычный шаг при ходьбе), вид сбоку',
     'Сейчас нога тянется к цели, пока таз стоит над опорной стопой: нога выпрямляется до конца, стопа не достаёт до пола и висит, тело '
     'остаётся в выпаде, откинувшись назад, с разведёнными руками. Справа таз идёт за стопой, стопа встаёт в 1,3 см от цели, и тело подтягивает вторую ногу.'),
    ('r4_step_side50', 'Шаг вбок на 50 см, вид спереди',
     'Сейчас стопа встаёт на 17 см ближе цели. Справа — в 4 см от неё.'),
    ('r4_step_back58', 'Шаг назад на 58 см, вид сбоку',
     'Сейчас стопа встаёт в 12 см от цели, тело остаётся в выпаде. Справа — в 1,2 см, тело приставляет вторую ногу.'),
]

TABLE = [('30 см', '8 из 8', '8 из 8'), ('40 см', '8 из 8', '8 из 8'), ('50 см', '4 из 8', '7 из 8'), ('58 см', '0 из 8', '6 из 8'),
         ('Все 32 шага: одним шагом, без добавочных', '19', '27'), ('Падений', '0', '0')]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Длинный шаг</h1>',
             '<section class="lead"><p>Первая часть варианта 1: мах, который доводит стопу до цели. Длинный шаг вставал коротко, потому что '
             'таз весь мах стоял над опорной стопой и нога выпрямлялась до упора (78,5 см), так и не дотянувшись. Человек в длинном шаге '
             '«падает» на новую ногу: таз идёт за стопой. Справа таз переносится к цели на 0,7 длины шага, пока стопа в воздухе, и опорная '
             'нога его толкает (<code>balance.asked_step_carry</code> 0,7). Сейчас выключено.</p>'
             '<p class="muted">Шаги по просьбе в 8 сторон. Сколько встали в 8 см от цели:</p><div class="wrap"><table>'
             '<tr><th>Длина</th><th>Сейчас</th><th>Таз идёт за стопой</th></tr>' +
             ''.join('<tr><td>' + a + '</td><td>' + b + '</td><td>' + c + '</td></tr>' for a, b, c in TABLE) +
             '</table></div><p class="muted">Не дотягивает пока только самый длинный шаг назад-вбок (58 см): 13–15 см. '
             'Это шаги по просьбе; шаги после толчка не трогал. Из набора сценариев меняются только шесть шагов по просьбе на 25 см, все проходят.</p></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Годится?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
