"""The page of the knockdown by the fist's speed (reactions.knockdown_head_from_mps; the owner's yes of 2 December 2026 after decision
238): the threshold of 8 m/s on films. Saved/Recon/w8/punch_page.html.
   python -I docs/recon/w8/build_punch_page.py"""
import importlib.util
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'punch_page.html')
NL = chr(10)

spec = importlib.util.spec_from_file_location('head_page', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_head_page.py'))
# (The head page's style and its video helper; its main() writes its own page, so the module is read, not run.)
source = open(spec.origin, encoding='utf-8').read().replace(NL + 'main()' + NL, NL)
shared = {'__file__': spec.origin}
exec(compile(source, spec.origin, 'exec'), shared)
HEAD = shared['HEAD'].replace('<title>Голова в шаге</title>', '<title>Нокдаун по скорости</title>')
video = shared['video']

FILMS = [
    ('w9_punch_side', 'Кулак сбоку в голову: 7 м/с (слева) и 9 м/с (справа), порог 8 м/с',
     'Один и тот же удар, только быстрее. 7 м/с: голова отлетает, тело делает шаг и стоит, рука к лицу. 9 м/с: ноги уходят, падает.'),
    ('w9_punch_front', 'Кулак спереди в лицо: 7 м/с и 10 м/с, порог 8 м/с',
     'Спереди сейчас не валит ни один удар, даже 11 м/с. С порогом: 7 м/с стоит, 10 м/с падает на спину.'),
    ('w9_punch_today', 'Удар 9 м/с сбоку: сейчас (слева) и по скорости (справа)',
     'Сейчас этот удар не валит: сумма удара по голове 34,6 Н·с при пороге 35, кулак попал на 3 см выше «точного» места. '
     'По скорости решает то, как быстро пришёл кулак, а не точность попадания.'),
]

# By the path's speed: how fast the fist reached the head, and the knockdowns of 3 punches (the fist as is, 3 cm lower and higher).
TABLE = [('Сбоку 5 м/с', '3,6–5,0', '2', '2'), ('Сбоку 6', '5,0–6,2', '2', '2'), ('Сбоку 7', '7,0–7,5', '2', '2'),
         ('Сбоку 8', '7,1–8,9', '2', '3'), ('Сбоку 9', '7,6–10,3', '2', '3'), ('Сбоку 10', '8,4–11,7', '3', '3'),
         ('Сбоку 11', '9,1–12,7', '2', '3'),
         ('Спереди 5–7', '4,7–7,4', '0', '0'), ('Спереди 8', '4,0–8,7', '0', '1'), ('Спереди 10', '10,7–11,6', '0', '3'),
         ('Спереди 9 и 11', '4,0–5,9', '0', '0')]


def main():
    parts = [HEAD, '<main>', '<h1>Нокдаун по скорости</h1>',
             '<section class="lead"><p>Вы сказали «да» на нокдаун от кулака в голову по его скорости. Сделал: удар в голову стоящего тела '
             'валит его, если кулак пришёл к голове со скоростью <b>8 м/с или быстрее</b> (<code>reactions.knockdown_head_from_mps</code>). '
             'Старое правило по сумме удара (35 Н·с) осталось, оно валит пинки в голову и выпады. Сейчас выключено, включу по вашему «годится».</p>'
             '<p>Пощёчины в сценариях приходят со скоростью 6,2–6,7 м/с и не валят. Два сценария «умеренного» удара в лицо '
             '(рука к лицу после удара, 8,1 м/с) с порогом упадут; их перенесу на 7 м/с, ожидания не меняю.</p>'
             '<p class="muted">42 удара: сбоку и спереди, кулак как есть, на 3 см ниже и выше. Сколько из 3 ударов свалили:</p>'
             '<div class="wrap"><table><tr><th>Скорость кулака по пути</th><th>Пришёл к голове, м/с</th><th>Сейчас</th><th>Порог 8 м/с</th></tr>' +
             ''.join('<tr><td>' + a + '</td><td>' + b + '</td><td>' + c + '</td><td>' + d + '</td></tr>' for a, b, c, d in TABLE) +
             '</table></div><p class="muted">Спереди на 9 и 11 м/с кулак не успевает за путём и приходит к лицу медленнее (4–6 м/с), поэтому и не валит.</p></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Порог 8 м/с годится?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
