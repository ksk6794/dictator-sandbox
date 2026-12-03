"""The page of decision 274 (the step a hit breaks off finished by the lead, weakened by the hit, through the recorded stop): one film of three pairs.
Saved/Recon/r4/finish_page/index.html with the film beside it (film.mp4), published from files.
   python -I docs/recon/r4/build_finish_page.py"""
import os
import shutil

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'finish_page')
FILM = os.path.join(REPO, 'Saved', 'Recon', 'r4', 'films', 'r4_finish.mp4')
_head = open(os.path.join(REPO, 'docs', 'recon', 'w8', 'build_head_page.py'), encoding='utf-8').read()
HEAD = _head.split('HEAD = """', 1)[1].split('"""', 1)[0].replace('<title>Голова в шаге</title>', '<title>Шаг влево после удара</title>')

BODY = """<main>
<h1>Шаг после удара доводится до конца</h1>
<section class="lead">
<p>Что было видно в прошлый раз: после шага влево и удара тело тянет назад, равновесие слегка теряется. Причина: удар сразу
обрывал запись, ноги останавливались, а тело ещё шло со скоростью шага. Корпус отклонялся назад до 13°.</p>
<p class="muted">Справа: удар не обрывает шаг. Запись доводит его и записанную остановку за ним до конца, но слабее: удар
в 60 Н·с оставляет половину силы, в 120 Н·с и больше — ничего. Второй удар, спотыкание или падение отпускают тело сразу,
как раньше. На десяти ударах в шаге: наклон назад 4° вместо 13,5°, один шаг на удар вместо 2,2, ни одного падения. Тело
встаёт в стойку позже, через 2,9 с вместо 1,5: остановка доигрывается до конца. Ничего не включено.</p>
<p class="muted">Чем это отступает от решения 266 («удар сразу отдаёт тело физике»): после удара на ходу запись тянет тело ещё
около секунды, ослабленная ударом. На ходу тело после удара проходит на 35 см дальше, чем сейчас. Без этой тяги тело шаг не
удерживает: в прошлый раз оно падало от 3 до 10 раз из 10.</p>
</section>
<section class="film">
<h3><span class="num">▶</span>Слева «как было в прошлом фильме», справа «как будет»: три случая подряд</h3>
<video controls muted playsinline preload="metadata" src="film.mp4"></video>
<p><b>1. Тот же шаг влево и удар, что в прошлом фильме</b> (60 Н·с). Будет: тело не отклоняется назад, ставит ногу и стоит.</p>
<p><b>2. Тот же шаг, удар на 0,1 с раньше</b> (60 Н·с). Будет: один шаг вместо двух, наклон назад 4° вместо 18°.</p>
<p><b>3. Ходьба вперёд, удар в грудь</b> (60 Н·с). Сейчас: тело сразу останавливается и делает шаг назад. Будет: тело
вздрагивает, доходит до записанной остановки и останавливается, потом маленький шаг.</p>
<p class="muted">Голова коротко дёргается в начале остановки, около 4,1 с. Так бывает и без удара, при переходе от старта шага
к остановке; это не от удара.</p>
</section>
<section class="lead">
<p class="ask">Шаг после удара справа выглядит устойчиво — годится?</p>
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
