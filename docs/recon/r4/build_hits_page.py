"""The page of R4's step after decision 248: a hit or a shove during a led walk or run gives the body to physics.
Saved/Recon/r4/hits_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_hits_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'hits_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_hits.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Удар на ходу</title>')

BODY = """<main>
<h1>Удар на ходу отдаёт тело физике</h1>
<section class="lead">
<p>Следующий шаг по решению 245 после вашего «да» ходьбе и бегу (решение 248). Сейчас ведение по записи при ударе только слабеет и через
полсекунды возвращается: тело продолжает идти по клипу, будто удара почти не было. Справа — новое правило: удар или толчок забирает ведение
целиком в тот же кадр, и дальше тело живёт своими мышцами и реакциями.</p>
<p class="muted">Лёгкий удар (меньше 20 Н·с за одно касание, например шлепок по лицу) ведение не обрывает: ударенная часть на полсекунды
отпускается, а ходьба продолжается. Нажим и захват, как и раньше, отбирают ведение в пропорции к силе. Ничего не включено.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как сейчас», справа «как будет»: три случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Удар в грудь на ходу</b> (60 Н·с). Сейчас тело почти не замечает удара и доходит свои шаги. Будет: ходьба обрывается,
тело вздрагивает, делает шаг назад и останавливается на ногах.</p>
<p><b>2. Толчок в спину на бегу</b> (60 Н·с за 0,1 с, на скорости 3,5 м/с). Сейчас бег не меняется. Будет: тело бросает вперёд,
оно выставляет руки и падает лицом вниз.</p>
<p><b>3. Лёгкий шлепок по лицу на медленной ходьбе</b>. Половины почти одинаковы: тело вздрагивает, идёт дальше и не падает.</p>
</section>
<section class="lead">
<p class="muted">Мир помогает телу только пока оно ведётся по записи: при ходьбе в среднем 5 весов тела, при беге 15–21 (цена точного
ведения из решения 246). После обрыва — ничего, кроме обычного ассиста стоящего тела (0,02 веса). Это теперь видно в каждом прогоне
отдельной строкой.</p>
<p class="ask">Правая половина годится, включаем?</p>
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
