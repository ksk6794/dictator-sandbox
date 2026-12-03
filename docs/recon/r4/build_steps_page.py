"""The page of R4's steps every way from either foot (decision 245's third step): one film of nine pairs, today's own step and the step led
through the sample's start and stop. Saved/Recon/r4/steps_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_steps_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'steps_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_steps.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаги в любую сторону</title>')

BODY = """<main>
<h1>Шаги в любую сторону, с любой ноги</h1>
<section class="lead">
<p>Следующий шаг по решению 245 после «удар на ходу отдаёт тело физике» (решение 266). Стоящее тело ведётся через записанный старт сэмпла
в нужную сторону с нужной ноги, делает шаг-два и останавливается по записанной остановке. Всё время шага тело симулируется: удар от 20 Н·с
обрывает ведение сразу, нажим и захват забирают его в пропорции к силе.</p>
<p class="muted">Слева — как тело делает шаг сейчас: своим собственным шагом той же ноги туда, куда запись ставит её первой (до 60 см).
Справа — шаг по записи. Вправо — зеркальные копии шагов влево. Ничего не включено.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как сейчас», справа «как будет»: девять случаев подряд, по 4 секунды</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1–4. Влево и вправо</b>, с левой и с правой ноги.</p>
<p><b>5–6. Назад</b> с левой и с правой ноги.</p>
<p><b>7–8. По диагонали</b>: вперёд-влево с левой ноги и назад-вправо с правой (остальные диагонали тоже есть, они в прогонах).</p>
<p><b>9. Удар в грудь слева на шаге влево</b> (60 Н·с). Ведение обрывается в момент удара; тело, которое уже шло влево, по инерции
переступает ещё три раза и останавливается на ногах.</p>
</section>
<section class="lead">
<p class="muted">Что поправлено по дороге. Запись укладывалась в мир по тазу, а в стойке сэмпла таз повёрнут относительно взгляда
(на 15,6° у этих стартов): шаг «влево» уходил на 15° вкось. Теперь запись повёрнута по тому, куда смотрит тело. Ступни скользили
в первые доли секунды, пока тело переходило из своей стойки в стойку записи; теперь нога над стоящей ступнёй ведётся вместе с ней.
Ступни проскальзывают за весь шаг в среднем на 16 см (было 25), чаще всего по 2–8 см в момент постановки. Мир помогает
телу, пока оно ведётся, в среднем 6 весов тела (у ходьбы было 5) — цена точного ведения из решения 246.</p>
<p class="ask">Шаги справа выглядят как шаги живого человека — годятся?</p>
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
