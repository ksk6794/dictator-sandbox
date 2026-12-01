"""The page of three get-ups for the owner after L8's session (1 December 2026): Saved/Recon/w8/l8_getups.html."""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'l8_getups.html')

FILMS = [
    ('l8_roll_back', 'Перекат с бока на спину, затем подъём',
     'Тело лежит на левом боку. Так начинались 12 из 16 подъёмов вашей сессии. Смотрите на 2,7–3,1 с (рука взлетает при перекате) и на 4,0–4,6 с (на коленях рука закидывается над головой).'),
    ('l8_roll_front', 'Перекат с бока на живот, затем подъём',
     'Тело лежит на правом боку и перекатывается на живот. Начало подъёма около 2,3 с.'),
    ('l8_clip_front', 'Подъём с живота без переката',
     'Для сравнения: тело лежит на животе и встаёт сразу по записанному движению, без переката. Так начинались 4 из 16 подъёмов сессии.'),
]

HEAD = """<title>Подъёмы после сессии L8</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* Layout: one column of video cards under a short lead; utilitarian, readable on a phone. */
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
main { max-width: 760px; margin: 0 auto; display: grid; gap: 20px; }
h1, h2 { font-family: var(--head); text-wrap: balance; margin: 0; }
h1 { font-size: 1.5rem; } h2 { font-size: 1.05rem; }
.lead { background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px 18px; display: grid; gap: 8px; }
.film { display: grid; gap: 8px; min-width: 0; }
.num { color: var(--accent); font-family: var(--head); margin-right: 8px; }
video { width: 100%; max-width: 100%; border-radius: 6px; background: #000; }
p { margin: 0; } .muted { color: var(--muted); }
.ask { font-weight: 600; }
</style>
"""


def main():
    parts = [HEAD, '<main>', '<h1>Подъёмы после сессии в шлеме</h1>',
             '<section class="lead"><p>Вы сказали: «некоторые подъёмы выглядят очень неестественно, тело странно дёргается и затем встаёт». '
             'По журналу сессии 12 из 16 подъёмов начинались с переката с бока; после переката записанное движение часто подходило плохо '
             '(наклон расходился на 55–63°), и тело тянулось к нему. Ниже два таких подъёма и, для сравнения, подъём без переката. '
             'Видео в реальном времени.</p>'
             '<p class="ask">Это тот рывок, который вы видели в шлеме? Или он был в другом месте подъёма?</p></section>']
    for i, (tag, title, note) in enumerate(FILMS, 1):
        with open(os.path.join(REPO, 'Saved', 'Films', tag, 'film.mp4'), 'rb') as f:
            data = base64.b64encode(f.read()).decode('ascii')
        parts.append('<section class="film"><h2><span class="num">%d</span>%s</h2>'
                     '<video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,%s"></video>'
                     '<p class="muted">%s</p></section>' % (i, title, data, note))
    parts.append('</main>')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(parts))
    print(OUT, os.path.getsize(OUT))


if __name__ == '__main__':
    main()
