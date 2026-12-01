"""The page of the staged roll's two film pairs (decision 193): Saved/Recon/w8/roll_pairs.html."""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'roll_pairs.html')

FILMS = [
    ('w8_pair_back', 'Перекат с бока на спину',
     'Справа (ПРОБА) перекат идёт 2,5 с вместо 0,6. Тело больше не дёргается в начале: мышцы набирают силу там, где тело лежит. '
     'Сначала руки и ноги плавно уходят назад, корпус ждёт; потом корпус опускается на спину, колени согнуты.',
     'Перекат на спину: годится?'),
    ('w8_pair_front', 'Перекат с бока на живот',
     'Справа перекат идёт около 2,7 с вместо 0,7, тоже без рывка в начале. Поза пока старая: только она переворачивает тело на живот. '
     'Моя поза с ладонью у груди оставляла тело на боку. Посмотрите на руки и на верхнее колено.',
     'Перекат на живот: стало лучше? Что с рукой и коленом не так?'),
]

HEAD = """<title>Перекат по шагам</title>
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
main { max-width: 900px; margin: 0 auto; display: grid; gap: 20px; }
h1, h2 { font-family: var(--head); text-wrap: balance; margin: 0; }
h1 { font-size: 1.5rem; } h2 { font-size: 1.05rem; }
.lead { background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px 18px; display: grid; gap: 8px; }
.film { display: grid; gap: 8px; min-width: 0; }
.num { color: var(--accent); font-family: var(--head); margin-right: 8px; }
video { width: 100%; max-width: 100%; border-radius: 6px; background: #000; }
p { margin: 0; } .muted { color: var(--muted); } .ask { font-weight: 600; }
</style>
"""


def main():
    parts = [HEAD, '<main>', '<h1>Перекат по шагам</h1>',
             '<section class="lead"><p>По вашим словам после сессии в шлеме: перекаты в 2–3 раза медленнее и без рывка в начале. '
             'Слева СЕЙЧАС, справа ПРОБА, одна и та же камера, реальное время. Рывок в начале был оттого, что набирающие силу мышцы '
             'тянули тело к позе падения, в которой оно не лежит; теперь они начинают с того, как тело лежит.</p>'
             '<p class="muted">Вздрагивание в первую секунду подъёма с живота без переката ещё не тронуто: это следующий шаг.</p></section>']
    for i, (tag, title, note, ask) in enumerate(FILMS, 1):
        with open(os.path.join(REPO, 'Saved', 'Films', tag, 'pair.mp4'), 'rb') as f:
            data = base64.b64encode(f.read()).decode('ascii')
        parts.append('<section class="film"><h2><span class="num">%d</span>%s</h2>'
                     '<video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,%s"></video>'
                     '<p class="muted">%s</p><p class="ask">%s</p></section>' % (i, title, data, note, ask))
    parts.append('</main>')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write('\n'.join(parts))
    print(OUT, os.path.getsize(OUT))


if __name__ == '__main__':
    main()
