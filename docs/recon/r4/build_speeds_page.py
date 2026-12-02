"""The page of decision 247: a slow walk, a walk, a fast walk and a run, led to the sample's clips, the trunk more upright.
Saved/Recon/r4/speeds_page.html.   python -I docs/recon/r4/build_speeds_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
PAIRS = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'speeds_page.html')
NL = chr(10)
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Ходьба и бег</title>')

FILMS = [
    (os.path.join(PAIRS, 'r4_speed_slow_walk.mp4'), 'Медленно и обычно',
     'Слева медленная ходьба (около 1 м/с: спокойная запись в 0,7 раза медленнее), справа обычная (около 1,5 м/с). Корпус в обеих '
     'выпрямлен против записи: на старте наклон 7–10° вместо 19°.'),
    (os.path.join(PAIRS, 'r4_speed_walk_fast.mp4'), 'Обычно и быстро',
     'Справа быстрая ходьба по бодрой записи (около 1,9 м/с), корпус выпрямлен наполовину. В первом шаге левая стопа ещё съезжает '
     'примерно на 20 см: стартовая стойка этой записи шире, чем у тела.'),
    (os.path.join(REPO, 'Saved', 'Films', 'r4_speed_run', 'film.mp4'), 'Бег',
     'Запись бега из образца (около 3,7 м/с): разгон, бег с фазой полёта, торможение и стойка, 9,5 м. Корпус выпрямлен на треть.'),
]


def video(path):
    with open(path, 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Ходьба и бег</h1>',
             '<section class="lead"><p>По решению 247: наклон корпуса уменьшен, а тело ходит медленно, обычно и быстро и бегает. '
             'Каждый проход — это начало движения, склеенное с остановкой, по записям человека из образца Epic. Тело ведётся по записи почти '
             'точно (таз отстаёт на 1–2 см, стопы на 1–4 см) и при этом остаётся физическим.</p>'
             '<p>Пока всё это проба: ходьба и бег только вперёд и с левой ноги, удар во время движения ещё не отбирает ведение, и ничего не '
             'включено.</p></section>']
    for index, (path, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(path))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Наклон теперь в порядке, и медленная, быстрая ходьба и бег выглядят естественно?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
