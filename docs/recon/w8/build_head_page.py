"""The page of decision 234's films: the head in a calm step, today and held steady. Saved/Recon/w8/head_page.html.
   python -I docs/recon/w8/build_head_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'head_page.html')
NL = chr(10)

HEAD = """<title>Голова в шаге</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* One column: a short lead, two film cards, one question. */
:root {
  --bg: #f3f4f1; --fg: #1c2119; --muted: #5b6455; --card: #ffffff; --line: #d6dbd0; --accent: #4f6b2a;
  --body: "Inter", system-ui, sans-serif; --head: "Space Grotesk", "Inter", system-ui, sans-serif;
}
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) {
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; color-scheme: dark } }
:root[data-theme="dark"] {
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; color-scheme: dark }
body { background: var(--bg); color: var(--fg); font-family: var(--body); font-size: 15px; line-height: 1.5;
  padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); padding-block: 24px 48px; }
main { max-width: 760px; margin: 0 auto; display: grid; gap: 22px; }
h1, h2, h3 { font-family: var(--head); text-wrap: balance; margin: 0; }
h1 { font-size: 1.5rem; } h3 { font-size: 1.02rem; }
.lead { background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px 18px; display: grid; gap: 8px; }
.film { display: grid; gap: 8px; min-width: 0; }
.num { color: var(--accent); font-family: var(--head); margin-right: 8px; }
video { width: 100%; max-width: 100%; border-radius: 6px; background: #000; }
p { margin: 0; } .muted { color: var(--muted); } .ask { font-weight: 600; }
.wrap { overflow-x: auto; }
table { border-collapse: collapse; font-variant-numeric: tabular-nums; font-size: 0.92rem; }
th, td { border-bottom: 1px solid var(--line); padding: 4px 10px; text-align: left; }
</style>
"""

FILMS = [
    ('w9_head_side', 'Шаг вбок по просьбе, вид спереди: сейчас (слева) и голова держится (справа)',
     'Тот же шаг, что на фильме 7 прошлой страницы. Голова болтала одинаково и сейчас, и с пробой: грудь за шаг поворачивается '
     'всего на 8°, а голова раскачивается на двух своих суставах, как на слабой пружине. Справа шея, пока тело стоит спокойно, '
     'демпфирована в 4 раза сильнее, как у человека, который держит голову в шаге.'),
    ('w9_head_side_close', 'То же близко',
     'Около 3,7–3,9 с слева голова заваливается к поднятой ноге и качается обратно; справа она идёт вместе с телом.'),
]

TABLE = [('Шаг вбок, без удара', '90°, 159°/с', '50°, 90°/с'),
         ('Шаг после толчка 30 Н·с в грудь', '103°, 224°/с', '103°, 223°/с'),
         ('Удар 30 Н·с в голову', '243°, 1420°/с', '223°, 1425°/с'),
         ('Стоит спокойно', '8°, 7°/с', '6°, 6°/с')]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Голова в шаге</h1>',
             '<section class="lead"><p>Вы сказали про фильм 7: «как-то сильно болтается голова». Это было и в сегодняшнем шаге, не только в пробе. '
             'Исправление: пока тело стоит или шагает спокойно, шея демпфирована сильнее (<code>reactions.head_steady_damping</code> 4). '
             'При любом ударе это снимается мгновенно и возвращается через секунду, поэтому от удара голова отлетает как сейчас. '
             'Сейчас выключено, включу по вашему «годится».</p>'
             '<p class="muted">Путь головы в пространстве за 2,1 с с начала события и самое быстрое её вращение:</p><div class="wrap"><table>'
             '<tr><th>Что</th><th>Сейчас</th><th>Голова держится</th></tr>' +
             ''.join('<tr><td>' + a + '</td><td>' + b + '</td><td>' + c + '</td></tr>' for a, b, c in TABLE) +
             '</table></div></section>']
    for index, (tag, head, text) in enumerate(FILMS, 1):
        parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
        parts.append(video(tag))
        parts.append('<p>' + text + '</p></section>')
    parts.append('<p class="ask">Годится?</p>')
    parts.append('</main>')
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
