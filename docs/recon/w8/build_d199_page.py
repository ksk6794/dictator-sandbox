"""The page of decision 199's two film pairs, now and the probe (reactions.hit_by_speed). Saved/Recon/w8/d199_pairs.html."""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'd199_pairs.html')
NL = chr(10)

FILMS = [
    ('d199_hand', 'Голова натыкается на руку, которая стоит на месте',
     'Стенд под одной рукой: рука держала грудь лежащего тела, отпустила и осталась висеть в воздухе (тёмная точка у стены). '
     'Тело встаёт медленно и упирается в неё головой. Слева это считается ударом по голове: тело бросает подъём, закрывает голову '
     'руками и падает. Справа это нажим неподвижной руки: тело встаёт. На стенде под одной рукой (150 падений) так брошено 22 '
     'попытки; с правилом ни одной, встают 147 из 150 вместо 136.'),
    ('d199_room', 'Стол, лежащий на теле',
     'Удар перебрасывает тело через стол, стол переворачивается. Слева стол лежит краем на голове; каждое движение переката '
     'меняет его вес на голове, это считается ударом, и шесть перекатов подряд брошены ради прикрытия головы (тело встаёт '
     'только на 44,7 с, за кадром). Справа неподвижная вещь, которая давит или на которую тело падает само, не считается ударом; '
     'пути расходятся уже при падении (тело падает рядом со столом, не под него), и тело встаёт на 13,7 с.'),
]

HEAD = """<title>Удар по скорости</title>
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
    parts = [HEAD, '<main>', '<h1>Удар определяется по скорости того, что движется на тело</h1>',
             '<section class="lead"><p>Ваше решение 199: тело, которое само натыкается на почти неподвижную руку, чувствует нажим, '
             'а не удар, и не бросает подъём ради прикрытия; быстрый толчок рукой в голову по-прежнему удар. В каждом видео слева '
             'СЕЙЧАС, справа ПРОБА; один и тот же сценарий, та же камера, реальное время.</p>'
             '<p class="muted">Удары кулаком и ногой по лежащему и встающему телу с правилом не изменились (те же хэши).</p></section>']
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
