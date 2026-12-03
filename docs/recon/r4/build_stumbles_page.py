"""The page of R4's stumble after a shove (decision 245's last step): one film of two pairs, today's body and the body's own stumble.
Saved/Recon/r4/stumbles_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_stumbles_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'stumbles_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_stumbles.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Спотыкание на бегу</title>')

BODY = """<main>
<h1>Толчок в спину на бегу: спотыкание вместо нырка</h1>
<section class="lead">
<p>Последний шаг по решению 245. Сейчас толчок в спину на бегу отдаёт тело физике, и оно ныряет вперёд на руки и лежит.
Справа — новое: через 0,1 с после толчка тело само ведёт себя заново, по частям, через записанное спотыкание из сэмпла,
выпрямляется в бег, останавливается и стоит. Удар во время спотыкания обрывает и это ведение, как любое.</p>
<p class="muted">В сэмпле нет записи, где толкнутый человек удерживается: его записи «толчков» заканчиваются падением. Единственное
записанное спотыкание с восстановлением — приземление после прыжка вперёд; его и взял. Поэтому спотыкание есть только для толчка
сзади на бегу. Толчки спереди, сбоку и на шаге остаются как сейчас. Ничего не включено.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как сейчас», справа «как будет»: два случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Толчок в спину на бегу</b> (60 Н·с за 0,1 с, на скорости 3,5 м/с). Сейчас тело ныряет на руки и лежит. Будет:
клюёт вперёд низко, головой вниз, два шага, снова бег, остановка на ногах.</p>
<p><b>2. То же, и через 0,6 с удар в грудь слева</b> (60 Н·с). Удар обрывает спотыкание, тело падает.</p>
</section>
<section class="lead">
<p class="muted">Пока тело ведётся по записи спотыкания, мир помогает ему в среднем 8 весов тела — та же цена точного ведения,
что у бега.</p>
<p class="ask">Спотыкание справа выглядит как у живого человека — годится?</p>
</section>
</main>
</body></html>
"""



def main():
    os.makedirs(OUT, exist_ok=True)
    shutil.copyfile(FILM, os.path.join(OUT, 'film.mp4'))
    with open(os.path.join(OUT, 'index.html'), 'w', encoding='utf-8', newline='\n') as handle:
        handle.write('<!DOCTYPE html>\n<html lang="ru">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n'
                     + HEAD + '</head>\n<body>\n' + BODY)
    print(os.path.join(OUT, 'index.html'))


main()
