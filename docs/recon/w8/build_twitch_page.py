"""The page of the get-up's first-second twitch (decision 193): four film pairs, now and the probe. Saved/Recon/w8/twitch_pairs.html."""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'twitch_pairs.html')

FILMS = [
    ('tw_getup_laid_front', 'Подъём с живота (как в вашем видео)',
     'Смотрите на ноги в первую секунду. Слева обе ноги поднимаются от бёдер в воздух и падают обратно; справа сначала '
     'разгибаются колени, потом поворачивается бедро, и ноги остаются на полу. Справа тело также не обмякает в первые 0,2 с. '
     'Центр масс: слева 13,1 → 14,3 → 12,7 см, справа 13,1 → 13,4 см.'),
    ('tw_getup_front', 'Подъём с живота после падения от удара',
     'То же самое на теле, которое упало от удара, а не было положено. Энергия в первые 0,3 с: 1,75 Дж слева, 0,33 Дж справа.'),
    ('tw_getup_laid_back', 'Подъём со спины',
     'Для сравнения: на спине ноги и так не поднимались, справа лишь гасится обмякание в первые доли секунды (2,06 Дж и 0,73 Дж).'),
    ('tw_getup_laid_front_left', 'Подъём с живота, тело чуть повёрнуто',
     'Движение подобрано с середины записи (0,77 с), так что сборка короче. Энергия в первые 0,3 с: 1,10 Дж и 0,52 Дж.'),
]

HEAD = """<title>Вздрагивание в начале подъёма</title>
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
p { margin: 0; } .muted { color: var(--muted); } .ask { font-weight: 600; }
</style>
"""


def main():
    parts = [HEAD, '<main>', '<h1>Вздрагивание в первую секунду подъёма</h1>',
             '<section class="lead"><p>Вы сказали: «странный рывок всего тела (особенно заметно в ногах ближе к тазу) в первую секунду, '
             'когда тело лежит, как будто мышцы резко сократились и расслабились». Это были две вещи. Сокращение: правое бедро при сборке '
             'поворачивалось на 94° вокруг своей оси с согнутым коленом, и голень описывала дугу вверх. Теперь колени разгибаются '
             'раньше, чем поворачиваются бёдра. Расслабление: в первые 0,2 с сила мышц шла от нуля, и тело обмякало. Теперь туловище '
             'и ноги с первого кадра демпфированы, руки нет.</p>'
             '<p>В каждом видео слева СЕЙЧАС, справа ПРОБА. Реальное время, одна камера, одни и те же секунды. После первой секунды '
             'подъём в обеих половинах одинаков.</p></section>']
    for i, (tag, title, note) in enumerate(FILMS, 1):
        with open(os.path.join(REPO, 'Saved', 'Films', tag, 'pair.mp4'), 'rb') as f:
            data = base64.b64encode(f.read()).decode('ascii')
        parts.append('<section class="film"><h2><span class="num">%d</span>%s</h2>'
                     '<video controls loop muted playsinline preload="metadata" src="data:video/mp4;base64,%s"></video>'
                     '<p class="muted">%s</p><p class="ask">Годится?</p></section>' % (i, title, data, note))
    parts.append('</main>')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as f:
        f.write(chr(10).join(parts))
    print(OUT, os.path.getsize(OUT))


if __name__ == '__main__':
    main()
