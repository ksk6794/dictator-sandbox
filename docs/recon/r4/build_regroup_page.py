"""The page of the struck step after decision 271 (its stance closed sooner after the lead's drop): one film of two pairs.
Saved/Recon/r4/regroup_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_regroup_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'regroup_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_regroup.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаг влево после удара</title>')

BODY = """<main>
<h1>Шаг влево после удара: ноги сводятся сразу</h1>
<section class="lead">
<p>Что было видно в прошлый раз: левая нога встаёт, а правая, оставшаяся сзади, ещё скользит по полу. Тело на миг стоит на одной
левой. Потом ноги оказываются широко, тело приседает и отклоняется назад и вбок. Правая нога приставляется только через 0,6 с
после того, как тело встало. Получался отдельный шаг уже после того, как равновесие найдено.</p>
<p class="muted">Справа: после удара на шаге тело приставляет ногу через 0,25 с, а не через 0,6. Это работает, если ноги разошлись не
больше чем на 32 см от обычной стойки; шире — ждёт как раньше. На десяти ударах: ни одного падения, 2,2 шага на удар (было 2,3).
Четыре удара из десяти заканчиваются стойкой на 0,3–1,3 с раньше, остальные не изменились. Ничего не включено.</p>
<p class="muted">Чего этим не убрать: скольжения правой ноги в первые 0,3 с. Его делает скорость, с которой тело шло в шаге. Другие
способы я пробовал и отбросил: поставить эту ногу сразу, привязать её к полу и другие. Шагов от них только больше, в двух
ударах из десяти тело падало.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как было в прошлом фильме», справа «как будет»: два случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Тот же шаг влево и удар, что в прошлом фильме</b> (60 Н·с). Будет: правая нога приставляется сразу за левой, тело стоит ровно
к 5,5 с, а не к 5,9.</p>
<p><b>2. Тот же шаг, удар на 0,1 с раньше</b> (60 Н·с). Будет: два шага вместо трёх, без шага за другую ногу.</p>
<p>Волосы в дальних кадрах теперь видны всегда: у причёски на расстоянии пропадали волосы, исправлено.</p>
</section>
<section class="lead">
<p class="ask">Шаг влево справа выглядит устойчиво — годится?</p>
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
