"""The page of decision 201's two film pairs, now and the probe (getup.keep_risen_stance_cm, balance.glide_loaded_soles).
Saved/Recon/w8/d201_pairs.html."""
import base64
import importlib.util
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'd201_pairs.html')
NL = chr(10)

# The page's style is decision 199's page's.
SPEC = importlib.util.spec_from_file_location('d199', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_d199_page.py'))

FILMS = [
    ('d201_onefoot_pair', 'Тело встало у стула на одну ногу (ваш фильм 18)',
     'Видео с 7,5 с; тело встаёт около 8,9 с. Слева, встав, оно сразу сползает тазом к середине между стопами, хотя вторая стопа '
     'ещё в воздухе, теряет равновесие, делает шаг 18 см, подтягивает вторую ногу и отводит руку в сторону. Справа таз смещается '
     'медленнее, вторая стопа просто опускается на пол (на 1,8 см), и тело стоит.'),
    ('d201_carried_pair', 'Тело встало у стула в стойке «нога вперёд» (ваши фильмы 19 и 20)',
     'Видео с 8,7 с; тело встаёт около 10,1 с. Слева, встав, оно переносит вес (сгибаются колени) и подтягивает заднюю ногу, '
     'чтобы собрать стойку. Справа остаётся стоять так, как встало, одна нога чуть впереди. Так сейчас 143 подъёма из 150: '
     'клипы подъёма заканчиваются со стопами примерно в 28 см от стойки тела. С пробой после подъёма шагают 6 тел из 150, и это '
     'шаги, нужные для равновесия (у стены, стола и стула); после следующего толчка стойка собирается, как раньше.'),
]


def main():
    page = importlib.util.module_from_spec(SPEC)
    source = open(SPEC.origin, encoding='utf-8').read().replace(chr(10) + 'main()' + chr(10), chr(10))
    exec(compile(source, SPEC.origin, 'exec'), page.__dict__)
    head = page.HEAD.replace('<title>Удар по скорости</title>', '<title>Стоит после подъёма</title>')
    parts = [head, '<main>', '<h1>Тело после подъёма: шатание и лишний шаг</h1>',
             '<section class="lead"><p>Вы сказали о фильмах 18–20: «в 18 он всё равно немного теряет равновесие и шатается» и «если '
             'он должен только стоять, то он двигает коленями и приподнимает ногу». Причин две, у каждой своя часть пробы. В каждом '
             'видео слева СЕЙЧАС, справа ПРОБА; тот же сценарий, та же камера, реальное время.</p></section>']
    for index, (tag, title, text) in enumerate(FILMS, start=1):
        with open(os.path.join(REPO, 'Saved', 'Films', tag, 'pair.mp4'), 'rb') as handle:
            data = base64.b64encode(handle.read()).decode('ascii')
        parts.append('<section class="film"><h2><span class="num">' + str(index) + '</span>' + title + '</h2>')
        parts.append('<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>')
        parts.append('<p>' + text + '</p><p class="ask">Годится?</p></section>')
    parts.append('</main>')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
