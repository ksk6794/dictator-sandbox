"""The page of the struck step made again after decision 270 (steps for a moving body): one film of three pairs.
Saved/Recon/r4/moving_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_moving_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'moving_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_moving.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Удар на шаге</title>')

BODY = """<main>
<h1>Удар на шаге: шаги для тела в движении</h1>
<section class="lead">
<p>Прошлый раз удар на шаге выглядел неустойчиво: тело теряло равновесие, голова запрокидывалась. Я прогнал не один удар, а десять:
в разные моменты шага и разной силы. В среднем выходило почти пять шагов на удар, иногда десять, и одно падение. После удара тело
ещё летит со скоростью шага. А оно делало «выбранный шаг» навстречу удару и подтягивало вторую ногу по полсекунды. Стоя на одной
ноге, оно снова заваливалось.</p>
<p class="muted">Справа: первые две секунды после удара на ходу тело делает только те шаги, которые нужны для равновесия. Руки не
отводятся в стороны, шея не мотается. На тех же десяти ударах — 2,3 шага вместо 4,8, ни одного падения. Ничего не включено.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как сейчас», справа «как будет»: три случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Шаг влево, удар в грудь слева</b> (60 Н·с). Будет: один шаг — и стоит.</p>
<p><b>2. Удар в грудь на ходу</b> (60 Н·с). Будет: удар гасится на месте, потом один шаг.</p>
<p><b>3. Толчок в спину на бегу</b> (60 Н·с). Почти как было: падение на руки, которое вы приняли.</p>
</section>
<section class="lead">
<p class="ask">Удар на шаге справа выглядит естественно — годится?</p>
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
