"""The page of the struck step made again after decision 267 (balance.clip_lead_drop_ready_s): one film of two pairs.
Saved/Recon/r4/ready_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_ready_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'ready_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_ready.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Удар на шаге</title>')

BODY = """<main>
<h1>Удар на шаге влево: без задранных рук</h1>
<section class="lead">
<p>Вы приняли шаги в любую сторону, кроме последнего: на ударе он задирал руки и дёргал головой. Причина: удар обрывает ведение
посреди шага, а тело ещё несёт скорость этого шага. Чувство падения принимало это за начало падения, и рука тянулась ловить пол —
1,7 секунды, пока тело шагало и вставало, а падения так и не было.</p>
<p class="muted">Справа: первые 0,3 с после обрыва ведения такой признак не считается началом падения. Настоящее падение
объявляется как всегда, поэтому толчок на бегу (второй случай) по-прежнему кончается падением на руки, которое вы приняли.
Ничего не включено.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как сейчас», справа «как будет»: два случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Шаг влево, удар в грудь слева</b> (60 Н·с). Будет: тело вздрагивает, рука на миг уходит в сторону, два шага — и стоит
(к 5,5 с вместо 6,9).</p>
<p><b>2. Толчок в спину на бегу</b> (60 Н·с). Почти без изменений: падение на руки.</p>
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
