# Builds the page of L3 (the hands at the struck place): twelve films of two halves, today's body on the left and, on the
# right, the body with the palm's hold on and with flat hands (Specs\physics\npc_body_palm.json); what each half did, read
# from its run, where to look, and one question a film. Each video is embedded as a data URI. Since 30 November two films
# of L4's half on the floor follow them (a lying body struck from a side; Saved\Recon\living\l4\pairs).
#   python -I docs\recon\living\build_l3_page.py   -> Saved\Recon\living\l3\page\living_body_l3.html
# (make_pairs.py Saved\Recon\living\l3\pairs_all.json ... join first, and Saved\Recon\living\l4\pairs.json.)
import base64, html, os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
HERE = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l3')
PAIRS_DIR = os.path.join(HERE, 'pairs')
PAIRS_L4 = os.path.join(REPO, 'Saved', 'Recon', 'living', 'l4', 'pairs')
OUT = os.path.join(HERE, 'page')
os.makedirs(OUT, exist_ok=True)

# group, pair, title, today's body, the trial, where to look, the question
FILMS = [
    ('Голова', 'l3_jaw_right', 'Удар в челюсть справа, 20 Н·с',
     'Через 0,15 с поднимается левая рука и 1,2 с держится перед лицом, не касаясь его: кисть в 10 см от места удара.',
     'Поднимается правая рука, со стороны удара, и ладонь ложится на правую сторону головы: 2,5 с, затем рука медленно опускается. Ладонь подходит к поверхности на 0,7 см и 0,7 с из 2,5 лежит не дальше сантиметра от неё.',
     'Какая рука идёт к голове и лежит ли ладонь на ней. Локоть выставлен вперёд, перед грудью: при локте вниз рука с этим скелетом не складывается к своей же щеке.',
     'Так браться за ударенное место естественно? И локоть вперёд не мешает?'),
    ('Голова', 'l3_face_front', 'Удар в лицо спереди, 20 Н·с',
     'Левая рука поднимается к лицу и 1,2 с висит перед ним.',
     'Левая ладонь ложится на лицо и держится 2,5 с (при ударе строго спереди рука любая: та, чьё плечо ближе).',
     'На ладонь: она закрывает лоб и глаз, пальцы почти прямые.',
     'Естественно ли так держаться за лицо?'),
    ('Голова', 'l3_nape', 'Удар в затылок сзади, 20 Н·с',
     'Реакции рук нет.',
     'Левая рука поднимается, локоть вверх и в сторону, ладонь ложится на затылок на 2,5 с.',
     'На руку за головой и на то, как она опускается.',
     'Так браться за затылок естественно?'),
    ('Живот и пах', 'l3_belly', 'Удар в живот спереди, 50 Н·с',
     'Тело сгибается, локти разведены в стороны и вынесены вперёд, кисти перед животом.',
     'Тело сгибается, предплечья ложатся поперёк живота, ладони одна над другой, локти у боков. Ладони в 4–6 см от поверхности живота: правая лежит на нём, левая на правой.',
     'На локти и на кисти.',
     'Теперь руки на животе выглядят естественно?'),
    ('Живот и пах', 'l3_groin', 'Удар в пах спереди, 50 Н·с',
     'То же, что с животом: локти в стороны и вперёд.',
     'Обе ладони на паху, одна над другой, локти у боков.',
     'На кисти и локти, пока тело согнуто.',
     'Так закрывать пах естественно?'),
    ('Два удара', 'l3_face_then_belly', 'Удар в лицо, через 1,2 с удар в живот',
     'Рука к лицу, затем тело сгибается (вы назвали это естественным).',
     'Ладонь на лице; второй удар снимает её с лица, и обе ладони идут на живот.',
     'На переход руки с лица на живот.',
     'По-прежнему естественно?'),
    ('После нокдауна', 'l3_knock_front', 'Нокдаун ударом в лицо, 50 Н·с',
     'Тело падает на спину, лежит полторы секунды с руками у головы и встаёт.',
     'Через 0,3 с после того, как тело легло, обе ладони ложатся на лицо и остаются на нём 2,5 с; подъём начинается после этого. Ладони в 0–0,5 см от лица, касаются его 1,8 с.',
     'На руки лежащего тела и на то, когда оно начинает вставать.',
     'Так держаться за лицо после нокдауна естественно? И 2,5 секунды до подъёма — столько, сколько нужно?'),
    ('На полу, под ударом', 'l3_cover_trunk', 'Лежащее тело ударили в живот, 60 Н·с',
     'Тело подтягивает колени и закрывается, руки перед грудью: «руки в области удара, но места не касаются».',
     'Над той же позой обе ладони идут на живот, одна на другой, и держатся там 2,7 с; до формы туловища им остаётся 4–5 см, подтянутые бёдра не дают прижать. До удара тело держалось за лицо после нокдауна; удар снимает руки с лица.',
     'На кисти после удара: где они лежат.',
     'Теперь руки на ударенном месте?'),
    ('На полу, под ударом', 'l3_cover_groin', 'Лежащее тело ударили в пах, 60 Н·с',
     'Закрывается, руки у груди.',
     'Обе ладони идут на пах, одна над другой.',
     'На кисти после удара.',
     'Так закрывать пах лёжа естественно?'),
    ('На полу, под ударом', 'l3_cover_leg', 'Лежащее тело ударили в левое бедро, 60 Н·с',
     'Закрывается, руки у груди; до бедра 12 и 21 см.',
     'Ладони идут на ударенное бедро и лежат вдоль него (в этом прогоне обе, в полусантиметре от бедра; рука, которая не дотягивается, остаётся в позе).',
     'На кисти после удара.',
     'Так браться за ударенную ногу естественно?'),
    ('Закрытие головы на полу: два варианта', 'l3_cover_head_a', 'Лежащее тело ударили в голову: локти сведены, кисти за головой',
     'Кисти за головой, локти разведены: «как будто качает пресс».',
     'Та же поза, но плечи доведены вперёд до предела сустава: локти сходятся перед лицом, кисти остаются за головой.',
     'На локти.',
     'Локти сведены достаточно, и так закрывать голову естественно?'),
    ('Закрытие головы на полу: два варианта', 'l3_cover_head_b', 'Лежащее тело ударили в голову: предплечья перед лицом',
     'То же, что слева на прошлой ленте.',
     'Предплечья сведены перед лицом и закрывают его, локти вместе.',
     'На предплечья и на то, видно ли лицо.',
     'Какой из двух вариантов ближе к тому, что вы имели в виду: этот или прошлый?'),
    ('L4 на полу: удар сбоку по лежащему телу', 'l4_lie_head', 'Лежащее тело ударили в голову сбоку, 15 Н·с (вид сверху, со стороны головы)',
     'Голова откатывается в сторону удара: за 0,2 с она проходит 12 см (у стоящего тела от того же удара 18 см). Затем руки закрывают голову.',
     'У лежащего тела ударенная часть «отдаёт» так же, как у стоящего: её мышцы на треть секунды слабеют, сустав подаётся по удару. Голова проходит 17 см.',
     'На голову в первые полсекунды после удара. Левая половина — тот же удар, что на ленте «Лёжа ударили: голова», о которой вы сказали «голова как будто не двигается» (15 Н·с сбоку: голова проходит 12 см за 0,2 с при 18–19 у стоящего); справа с «отдачей» она проходит 17 см.',
     'Правая половина читается как голова, которая реагирует на удар? Или разницы между половинами не видно?'),
    ('L4 на полу: удар сбоку по лежащему телу', 'l4_lie_trunk', 'Лежащее тело ударили в грудь сбоку, 50 Н·с (вид сверху, со стороны головы)',
     'Туловище сдвигается на 10 см за 0,2 с (у стоящего 12,6), затем тело подтягивает колени и закрывает живот обеими руками на три секунды.',
     'То же с «отдачей» ударенной части: туловище проходит те же 10 см, на глаз разницы нет.',
     'На туловище в момент удара и на то, что тело делает после.',
     'Так тело на полу реагирует на удар в бок достаточно?'),
]


# What the owner said of a film; the films without an entry wait for the owner's look.
ANSWERS = {
}


def esc(text):
    return html.escape(str(text), quote=True)


def data_uri(path):
    return 'data:video/mp4;base64,' + base64.b64encode(open(path, 'rb').read()).decode('ascii')


sections, links, number = [], [], 0
groups = []
for film in FILMS:
    if film[0] not in groups:
        groups.append(film[0])
for index, group in enumerate(groups, 1):
    cards = []
    for g, pair, title, now, trial, look, ask in FILMS:
        if g != group:
            continue
        number += 1
        said = ANSWERS.get(pair)
        closing = ('<p class="said"><span>Ваш ответ</span> {}</p>'.format(esc(said)) if said
                   else '<p class="ask"><span class="open">Ждёт вашего взгляда</span> {}</p>'.format(esc(ask)))
        cards.append('''<figure class="card" id="film-{n}"><video controls muted loop playsinline preload="metadata" src="{src}"></video>
<figcaption><p class="num">Лента {n}</p><h3>{title}</h3>
<dl><div><dt>Сейчас</dt><dd>{now}</dd></div><div><dt>Проба</dt><dd>{trial}</dd></div><div><dt>Куда смотреть</dt><dd>{look}</dd></div></dl>
{closing}</figcaption></figure>'''.format(n=number, src=data_uri(os.path.join(PAIRS_DIR if pair.startswith('l3_') else PAIRS_L4, pair + '.mp4')), title=esc(title), now=esc(now),
                                         trial=esc(trial), look=esc(look), closing=closing))
    sections.append('<section id="g{i}"><h2>{title}</h2><div class="grid">{cards}</div></section>'.format(i=index, title=esc(group), cards=''.join(cards)))
    links.append('<a href="#g{i}">{title}</a>'.format(i=index, title=esc(group)))

page = '''<title>Живое тело, L3</title>
<meta name="claude:viewport-fit-sides" content="cover">
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Inter:wght@400;500;600&family=Manrope:wght@700;800&display=swap">
<style>
/* Layout: a short header, then the films one a row (each is two halves side by side), the picture first and under it what each half did. */
:root {{ --bg:#f4f5f3; --surface:#ffffff; --fg:#1c2421; --muted:#5d6a64; --line:#d8ded9; --accent:#1f6f8b;
  --display:"Manrope","Inter",system-ui,sans-serif; --body:"Inter",system-ui,-apple-system,"Segoe UI",sans-serif; }}
@media (prefers-color-scheme: dark) {{ :root:not([data-theme="light"]) {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }} }}
:root[data-theme="dark"] {{ --bg:#121615; --surface:#1a201e; --fg:#e3eae6; --muted:#9aaaa3; --line:#2b3532; --accent:#6cc0dc; color-scheme:dark; }}
* {{ box-sizing:border-box; }}
body {{ background:var(--bg); color:var(--fg); font-family:var(--body); font-size:15px; line-height:1.55;
  padding-left:max(16px, env(safe-area-inset-left, 0px)); padding-right:max(16px, env(safe-area-inset-right, 0px)); padding-block:28px 56px; }}
main {{ max-width:1120px; margin:0 auto; display:grid; gap:34px; }}
h1, h2, h3 {{ font-family:var(--display); margin:0; text-wrap:balance; }}
h1 {{ font-size:28px; }} h2 {{ font-size:22px; }} h3 {{ font-size:17px; }}
header, section {{ display:grid; gap:14px; min-width:0; }}
.lede {{ color:var(--muted); max-width:72ch; margin:0; }}
nav {{ display:flex; flex-wrap:wrap; gap:8px 16px; font-weight:500; }}
a {{ color:var(--accent); }}
a:focus-visible, video:focus-visible {{ outline:2px solid var(--accent); outline-offset:2px; }}
.grid {{ display:grid; gap:18px; }}
.card {{ margin:0; background:var(--surface); border:1px solid var(--line); border-radius:10px; overflow:hidden; display:grid; align-content:start; min-width:0; }}
video {{ width:100%; max-width:100%; display:block; background:#000; aspect-ratio:1120/470; object-fit:contain; }}
figcaption {{ padding:14px 16px 16px; display:grid; gap:10px; min-width:0; }}
.num {{ margin:0; font-size:12.5px; font-weight:600; letter-spacing:.06em; text-transform:uppercase; color:var(--accent); font-variant-numeric:tabular-nums; }}
dl {{ margin:0; display:grid; gap:6px; }}
dl div {{ display:grid; grid-template-columns:8.5rem minmax(0, 1fr); gap:4px 12px; }}
dt {{ color:var(--muted); font-weight:500; }}
dd {{ margin:0; max-width:78ch; }}
@media (max-width: 560px) {{ dl div {{ grid-template-columns:1fr; }} }}
.ask {{ margin:0; font-weight:600; }}
.said {{ margin:0; color:var(--muted); }}
.said span, .ask .open {{ display:inline-block; margin-right:8px; padding:1px 8px; border-radius:999px; border:1px solid var(--line); font-size:12.5px; font-weight:600; color:var(--fg); }}
.ask .open {{ border-color:var(--accent); color:var(--accent); }}
.note {{ margin:0; max-width:78ch; padding:12px 14px; border:1px solid var(--line); border-radius:10px; background:var(--surface); }}
</style>
<main>
<header>
<h1>Живое тело, L3</h1>
<p class="lede">Руки на ударенном месте. Двенадцать лент из двух половин и ещё две об ударе сбоку по лежащему телу (L4): слева тело как сейчас, справа проба; подписи СЕЙЧАС и ПРОБА стоят в кадре. Удар приходит в начале второй секунды. Под каждой лентой написано, что сделало тело в каждой половине, куда смотреть и один вопрос.</p>
<p class="note">Ничего из этого не включено. В пробе два изменения сразу, и одно без другого не работает: (1) ладонь кладётся на само ударенное место, рукой со стороны удара, на 2,5 с; (2) кисти тела стали плоскими. У сегодняшней кисти форма для столкновений — брусок толщиной 6,5 см, из них 4,7 см со стороны ладони: такая кисть не может лечь на голову, а когда касается её, видимая ладонь висит в трёх сантиметрах. (Ленты 11 и 12 — только другая поза закрытия головы, на сегодняшнем теле; ленты 13 и 14 — сегодняшние кисти в обеих половинах.) С ночи 30 ноября плоская кисть весит как сегодняшняя: брусок остаётся для массы и ни с чем не сталкивается, так что меняется только то, чего кисть касается. С плоскими кистями как телом весь набор проходит (267 из 268, как сейчас), таблицы толчков, нокдаунов, вставаний и захватов держатся. За решённую границу выходит одна цифра: самый большой скачок команды мышцам 457 Н·м вместо 439 (тот же скачок в тех же двух сценариях). Поэтому решение за вами: принять плоские кисти с исключением для этой цифры или нет (строка 15 списка «на ваш взгляд»); переключение — один скрипт.</p>
<nav>{links}</nav>
</header>
{sections}
</main>'''.format(links=''.join(links), sections=''.join(sections))

out = os.path.join(OUT, 'living_body_l3.html')
with open(out, 'w', encoding='utf-8') as f:
    f.write(page)
print('written', out, round(os.path.getsize(out) / 1e6, 2), 'MB')
