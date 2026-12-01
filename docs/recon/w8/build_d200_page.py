"""The page of decision 200's two film pairs, now and the probe (fall.ready_catch_sign). Saved/Recon/w8/d200_pairs.html."""
import base64
import importlib.util
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'd200_pairs.html')
NL = chr(10)

# The page's style is decision 199's page's.
SPEC = importlib.util.spec_from_file_location('d199', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'build_d199_page.py'))

FILMS = [
    ('d200_wall_pair', 'Удар 200 Н·с боком к стене (ваш фильм 10)',
     'Смотрите на руку, которая дальше от стены, с 3,4 по 4,3 с (видео начинается с 2,7 с). Слева: ближняя рука упирается в стену, '
     'шаг уже поймал тело, и в этот момент дальняя рука резко взлетает выше плеча, а через полсекунды так же резко падает вниз. '
     'Справа она не поднимается: новая «ловля» рукой начинается, только пока тело ещё действительно падает. Упор в стену тот же.'),
    ('d200_thigh_pair', 'Толчок 200 Н·с в бедро: тело спотыкается и устаивает',
     'Тот же механизм, слабее: слева около 4,1 с левая рука на мгновение выбрасывается в сторону и сразу возвращается, справа нет. '
     'Других изменений нет: из 302 сценариев сдвинулись только эти два, исходы 160 толчков прежние.'),
]


def main():
    page = importlib.util.module_from_spec(SPEC)
    source = open(SPEC.origin, encoding='utf-8').read().replace(chr(10) + 'main()' + chr(10), chr(10))
    exec(compile(source, SPEC.origin, 'exec'), page.__dict__)
    head = page.HEAD.replace('<title>Удар по скорости</title>', '<title>Взмах руки у стены</title>')
    parts = [head, '<main>', '<h1>Лишний взмах руки при восстановлении равновесия</h1>',
             '<section class="lead"><p>Вы сказали о фильме 10: «во время восстановления равновесия после удара быстро взмахивает рукой — '
             'это лишнее и выглядит неестественно». Причина: когда шаг уже поймал тело, направление «падения» повернулось, ближняя рука '
             'отпустила упор, и тут же начала «ловить пол» другая рука, хотя падения уже не было. В каждом видео слева СЕЙЧАС, справа '
             'ПРОБА; тот же сценарий, та же камера, реальное время.</p></section>']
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
