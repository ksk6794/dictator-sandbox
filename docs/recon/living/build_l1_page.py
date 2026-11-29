# Builds the page of L1: the films of step 0 (decision 108), numbered, one question each, and, once they are made, the breath's
# two films of two halves. Each video is embedded as a data URI.
#   python -I docs\recon\living\build_l1_page.py            -> Saved\Recon\living\l1_page\living_body_l1.html
#   python -I docs\recon\living\build_l1_page.py breath [n]  the same with the breath's section, its first n films (make_l1_breath.py ... join first)
import base64, html, json, os, subprocess, sys

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living')
OUT = os.path.join(HERE, 'l1_page')
os.makedirs(OUT, exist_ok=True)
FILMS = os.path.join(REPO, 'Saved', 'Films')
BREATH = os.path.join(HERE, 'l1_breath')

# tag, title, what the run did (read from its metrics.json), where to look, the crop of the picture (w:h:x:y of 1280 by 720) or None
STEP0 = [
    ('l1_table_forward', 'Падение вперёд на стол',
     'Удар 200 Н·с в спину, стол в 70 см перед телом. Тело падает грудью на стол (голова приходит в столешницу на 3,2 м/с), сползает на колени, лежит на столе 2,5 с и встаёт с первой попытки.', None),
    ('l1_table_side', 'Толчок вбок на стол',
     'Удар 200 Н·с в грудь справа, стол в 70 см слева. Тело не падает: опирается бедром о край стола, делает три шага и встаёт ровно.', None),
    ('l1_chair_back', 'Падение назад на стул',
     'Удар 200 Н·с в грудь спереди, стул в 75 см за спиной. Тело садится на пол спиной к стулу. Первая попытка встать брошена (тело упёрлось в стул), вторая удаётся.', None),
    ('l1_wall_back', 'Падение назад у стены',
     'Удар 200 Н·с в грудь спереди, стена в 75 см за спиной. Тело бьётся о стену головой на 1,4 м/с, сползает по ней и садится; встаёт с первой попытки.', None),
    ('l1_wall_side', 'Толчок вбок в стену',
     'Удар 200 Н·с в грудь слева, стена в 75 см справа. Тело приваливается к стене и не падает. Через полторы секунды оно начинает переставлять ноги, чтобы собрать стойку, делает семь шагов и через 3,9 с после удара падает вперёд; затем встаёт.', None),
    ('l1_wall_forward', 'Падение вперёд на стену',
     'Удар 200 Н·с в спину, стена в 75 см перед телом. Тело бьётся о стену головой на 1,7 м/с, сползает по ней на колени, заваливается на спину и встаёт с первой попытки.', None),
    ('l1_chair_back_stays', 'Неудобная поза у стула',
     'То же падение, что на ленте 3, но тело не встаёт (так оно лежит, пока игрок стоит рядом). Сидит, привалившись к стулу, голова свесилась, колени подняты; 6 с не меняет позу.', None),
    ('l1_lie_arm_across', 'Неудобная поза на полу',
     'Тело лежит на спине. Рука игрока берёт левое предплечье, переносит через грудь на другую сторону и отпускает на 6,3 с. Тело перекатывается вслед за рукой на бок и остаётся так, как его оставили.', '800:450:240:110'),
    ('l1_two_chest', 'Два удара в грудь подряд',
     'Два удара по 30 Н·с с промежутком 0,4 с. После первого тело только отклоняется, второй застаёт его на отклонении: шаг назад, через секунду второй шаг, собирающий стойку.', '640:360:330:170'),
    ('l1_face_belly', 'Удар в лицо, сразу за ним в живот',
     'Удар в лицо 20 Н·с, через 0,6 с удар в живот 50 Н·с. Рука идёт к лицу, после второго удара тело сгибается, обе руки идут к животу, четыре шага.', '640:360:330:170'),
    ('au_hit_face_20', 'Лицо спереди, 20 Н·с',
     'Лента аудита, о которой вы ничего не сказали. Голова уходит на 20,6 см, рука поднимается к лицу, голова поворачивается к удару. Без шага.', '640:360:330:170'),
    ('au_hit_thigh_back_40', 'Левое бедро сзади (под колено), 40 Н·с',
     'Лента аудита, о которой вы ничего не сказали. Колено сгибается на 7°, тело стоит без шага.', '640:360:330:170'),
]

PAIRS = [
    ('l1_breath_getup', 'Подъём из дышащего тела',
     'Тело лежит на спине, игрок стоит рядом. На двенадцатой секунде игрок уходит, и тело встаёт. Вопрос: правая половина выглядит живее левой и подъём в ней не хуже?'),
    ('l1_breath_cover_impulse', 'Дыхание под укрытием',
     'То же, но на шестой секунде лежащее тело получает удар 40 Н·с в бок груди (на третьей секунде ленты). Тело закрывается руками и держит укрытие, пока игрок рядом. Вопрос: дыхание под укрытием выглядит естественно?'),
    ('l1_breath_prone', 'Дыхание лёжа на груди',
     'Тело сбито ударом в спину и лежит на груди. Здесь дыхание слабее: между вдохами тело неподвижно до 1,8 с. Вопрос: так годится или лёжа на груди дыхание должно быть заметнее?'),
]


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


def cropped(tag, crop):
    source = os.path.join(FILMS, tag, 'film.mp4')
    if not crop:
        return source
    target = os.path.join(OUT, tag + '.mp4')
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', source, '-vf', 'crop=' + crop, '-pix_fmt', 'yuv420p', target], check=True)
    return target


cards = []
for number, (tag, title, fact, crop) in enumerate(STEP0, 1):
    shape = 'wide' if not crop or crop.startswith('800') else 'tall'
    cards.append('''<figure class="card {shape}" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3><p class="fact">{fact}</p><p class="ask">Естественно или нет?</p></figcaption></figure>'''.format(
        shape=shape, n=number, src=data_uri(cropped(tag, crop)), title=esc(title), fact=esc(fact)))

breath = ''
if 'breath' in sys.argv:
    note = open(os.path.join(BREATH, 'note.txt'), encoding='utf-8').read().strip() if os.path.exists(os.path.join(BREATH, 'note.txt')) else ''
    pair_cards = []
    shown = PAIRS[:int(sys.argv[-1])] if sys.argv[-1].isdigit() else PAIRS
    for letter, (name, title, fact) in zip('АБВ', shown):
        pair_cards.append('''<figure class="card pair" id="pair-{l}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {l}</p><h3>{title}</h3><p class="fact">{fact}</p></figcaption></figure>'''.format(
            l=letter, src=data_uri(os.path.join(BREATH, name + '.mp4')), title=esc(title), fact=esc(fact)))
    breath = '''<section id="breath"><h2>Дыхание лежащего тела</h2>
<p class="lede">Ленты из двух половин: слева тело как сейчас, справа проба с дыханием (оно начинается через 2,5 с после того, как тело легло). Подписи СЕЙЧАС и ПРОБА стоят в кадре. Смотрите на плечи и локти лежащего тела: с каждым вдохом плечи поднимаются, локти расходятся на 3–5 см.</p>
{note}<div class="grid one">{cards}</div></section>'''.format(note='<p class="lede">{}</p>'.format(esc(note)) if note else '', cards=''.join(pair_cards))
    # The breath of a body on its chest (make_l1_front.py ... join): shown once its films are there.
    front_dir = os.path.join(HERE, 'l1_front')
    FRONT = [
        ('l1_front_shove', 'Лёжа на груди плашмя',
         'Тело сбито толчком двух рук и лежит на груди плашмя. Слева дыхание как включено сейчас, справа новое: на вдохе поднимаются середина спины (на 0,8 см) и плечи (на 2 см), голова остаётся на полу.'),
        ('l1_front_blow', 'Лёжа на груди полубоком',
         'Тело сбито ударом в спину и лежит полубоком, грудью к полу (то же падение, что на ленте В). Слева как сейчас, справа новое дыхание: спина и плечи ходят на 0,6–1,2 см.'),
    ]
    if all(os.path.exists(os.path.join(front_dir, name + '.mp4')) for name, _, _ in FRONT):
        front_cards = []
        for letter, (name, title, fact) in zip('ГД', FRONT):
            front_cards.append('''<figure class="card pair" id="pair-{l}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {l}</p><h3>{title}</h3><p class="fact">{fact}</p></figcaption></figure>'''.format(
                l=letter, src=data_uri(os.path.join(front_dir, name + '.mp4')), title=esc(title), fact=esc(fact)))
        breath += '''<section id="front"><h2>Дыхание лёжа на груди: новая проба</h2>
<p class="lede">Слева дыхание, как оно включено сейчас; справа проба: тело, чья грудь смотрит в пол, дышит другой позой. Смотрите на спину между лопатками и поясницей и на плечи.</p>
<div class="grid one">{cards}</div></section>'''.format(cards=''.join(front_cards))

page = '''<title>Живое тело, L1</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
/* Layout: a short header, then numbered films in a grid, the picture first and what the run did under it; the pairs one a row. */
:root {{ --bg:#f4f5f3; --surface:#ffffff; --fg:#1c2421; --muted:#5d6a64; --line:#d8ded9; --accent:#1f6f8b;
  --display:"Manrope","Inter",system-ui,sans-serif; --body:"Inter",system-ui,-apple-system,"Segoe UI",sans-serif; }}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }} }}
:root[data-theme="dark"] {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }}
* {{ box-sizing:border-box; }}
body {{ background:var(--bg); color:var(--fg); font-family:var(--body); font-size:15px; line-height:1.55;
  padding-left:max(16px, env(safe-area-inset-left, 0px)); padding-right:max(16px, env(safe-area-inset-right, 0px)); padding-block:28px 56px; }}
main {{ max-width:1180px; margin:0 auto; display:grid; gap:34px; }}
h1, h2, h3 {{ font-family:var(--display); margin:0; text-wrap:balance; }}
h1 {{ font-size:28px; }} h2 {{ font-size:22px; }} h3 {{ font-size:16px; }}
header, section {{ display:grid; gap:14px; min-width:0; }}
.lede {{ color:var(--muted); max-width:72ch; margin:0; }}
nav {{ display:flex; flex-wrap:wrap; gap:8px 16px; font-weight:500; }}
a {{ color:var(--accent); }}
a:focus-visible, video:focus-visible {{ outline:2px solid var(--accent); outline-offset:2px; }}
.grid {{ display:grid; grid-template-columns:repeat(auto-fill, minmax(min(100%, 420px), 1fr)); gap:16px; }}
.grid.one {{ grid-template-columns:1fr; }}
.card {{ margin:0; background:var(--surface); border:1px solid var(--line); border-radius:10px; overflow:hidden; display:grid; align-content:start; min-width:0; }}
video {{ width:100%; max-width:100%; display:block; background:#000; aspect-ratio:16/9; object-fit:contain; }}
.card.tall video {{ aspect-ratio:16/9; }}
.card.pair video {{ aspect-ratio:20/9; }}
figcaption {{ padding:12px 14px 14px; display:grid; gap:6px; min-width:0; }}
.num {{ margin:0; font-size:12.5px; font-weight:600; letter-spacing:.06em; text-transform:uppercase; color:var(--accent); font-variant-numeric:tabular-nums; }}
.fact {{ margin:0; }}
.ask {{ margin:0; color:var(--muted); font-weight:500; }}
</style>
<main>
<header>
<h1>Живое тело, L1</h1>
<p class="lede">Двенадцать лент того, что вы ещё не оценивали: падения у мебели и у стены, неудобная поза, два удара подряд и две ленты аудита, о которых вы ничего не сказали. Код коммита fb93c07, 29 ноября 2026. Под каждой лентой стоит то, что тело сделало в этом прогоне. Вопрос по каждой один: естественно или нет.</p>
<nav><a href="#step0">Ленты 1–12</a>{breath_link}{front_link}</nav>
</header>
<section id="step0"><h2>Ленты, которых вы ещё не оценивали</h2>
<div class="grid">{cards}</div></section>
{breath}
</main>'''.format(cards=''.join(cards), breath=breath, breath_link='<a href="#breath">Дыхание</a>' if breath else '', front_link='<a href="#front">Дыхание на груди</a>' if 'id="front"' in breath else '')

out = os.path.join(OUT, 'living_body_l1.html')
with open(out, 'w', encoding='utf-8') as f:
    f.write(page)
print('written', out, round(os.path.getsize(out) / 1e6, 2), 'MB')
