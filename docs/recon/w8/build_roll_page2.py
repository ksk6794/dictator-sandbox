"""The page of the staged roll's two film pairs (decision 193): Saved/Recon/w8/roll_pairs.html."""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'roll_pairs2.html')

FILMS = [
    ('w8_pair_toback', 'Тело на боку лицом к полу: перекат на спину вместо живота',
     'Слева сейчас: перекат на живот за 0,7 с. Справа проба: тот же перекат на спину, что вам понравился (2,5 с, без рывка), '
     'затем подъём со спины. Так будут вставать все тела, лежащие на боку; перекатов на живот больше не будет. '
     'Встаёт с первой попытки во всех восьми сценариях с перекатом, на 2 с позже.',
     'Годится?'),
    ('w8_pair_rate05', 'Подъём с живота в 1,5 раза медленнее',
     'Темп подъёма 0,5 вместо 0,75: от начала до стояния 6,4 с вместо 4,7.',
     'Этот темп?'),
    ('w8_pair_rate04', 'Подъём с живота почти в 2 раза медленнее',
     'Темп 0,4: 7,7 с вместо 4,7. Вздрагивание в первую секунду ещё не тронуто, оно есть в обеих половинах.',
     'Или этот?'),
]

HEAD = """<title>Перекат на спину и темп</title>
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
    parts = [HEAD, '<main>', '<h1>Перекат на спину и темп подъёма</h1>',
             '<section class="lead"><p>По вашему ответу: перекат на спину годится, на живот нет; подъёмы медленнее в 1,5–2 раза.'
             'Слева СЕЙЧАС, справа ПРОБА, одна и та же камера, реальное время.</p>'
             '</section>']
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
