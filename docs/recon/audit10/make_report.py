# Audit 10: the report. Writes the owner's page (Russian; Saved/Films/a10_report/index.html with the pair films beside it, for
# publish_files) and docs/recon/audit10/report.md (English, the repo's record). Reads report_fixes.py, map.md and, if it is there,
# closing.json (the figures of the closing checks). python docs/recon/audit10/make_report.py
import html
import json
import os
import re
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, HERE)
import report_fixes as R

OUT = os.path.join(ROOT, 'Saved', 'Films', 'a10_report')
os.makedirs(os.path.join(OUT, 'films'), exist_ok=True)
closing = {}
if os.path.exists(os.path.join(HERE, 'closing.json')):
    closing = json.load(open(os.path.join(HERE, 'closing.json'), encoding='utf-8'))

# The map: the group table and the film rows of map.md.
groups, films = [], []
part = ''
for line in open(os.path.join(HERE, 'map.md'), encoding='utf-8'):
    if line.startswith('## '):
        part = line.strip()
    cells = [c.strip() for c in line.strip().strip('|').split('|')]
    if not line.startswith('|') or cells[0] in ('State', '---'):
        continue
    if part == '## By group':
        groups.append(cells)
    elif part == '## By film':
        films.append(cells)

STATE_RU = {'standing': 'стоит', 'standing, then a stagger': 'стоит, затем шатается', 'standing, pushed or held': 'стоит, толкают или держат',
            'standing, then a fall': 'стоит, затем падает', 'lying': 'лежит', 'getting up': 'встаёт', 'led by a clip': 'ведут клипом', 'all': 'все'}
STIM_RU = {'a blow': 'удар', 'a command': 'команда', 'a hold, a press': 'захват, давление', 'a viewer near': 'зритель рядом', 'none': 'ничего',
           'a kick': 'удар ногой', 'a grab, a pull': 'захват, тяга', 'a shove by hand': 'толчок рукой', 'a wall': 'стена', 'furniture': 'мебель', 'a push': 'толчок'}
E = html.escape


def video(tag, caption):
    source = os.path.join(ROOT, 'Saved', 'Films', tag, 'pair.mp4')
    target = os.path.join(OUT, 'films', tag + '.mp4')
    if os.path.exists(source) and (not os.path.exists(target) or os.path.getmtime(source) > os.path.getmtime(target)):
        shutil.copyfile(source, target)
    return ('<figure><video controls loop muted playsinline preload="metadata" src="films/%s.mp4"></video>'
            '<figcaption>%s <span class="halves">слева до, справа после</span></figcaption></figure>' % (tag, E(caption)))


def card(f, question, choices):
    rows = ''
    for label, key in (('Было', 'was'), ('Стало', 'now'), ('Цифры', 'nums'), ('Цена', 'price')):
        if f[key]:
            rows += '<dt>%s</dt><dd>%s</dd>' % (label, E(f[key]))
    if f['advice']:
        rows += '<dt>Совет</dt><dd>%s</dd>' % E(f['advice'])
    radios = ''.join('<label><input type="radio" name="fix%d" id="fix%d_%s" value="%s"> %s</label>' % (f['n'], f['n'], value, E(text), E(text))
                     for value, text in choices)
    return ('<article class="fix %s" id="fix-%d"><header><span class="num">%d</span><h3>%s</h3><span class="pill %s">%s</span></header>'
            '<p class="meta"><code>%s</code> · решение %d · тема %s</p><div class="films">%s</div><dl>%s</dl>'
            '<fieldset class="ask" data-fix="%d" data-title="%s"><legend>%s</legend>%s</fieldset></article>') % (
        'on' if f['on'] else 'off', f['n'], f['n'], E(f['title']), 'on' if f['on'] else 'off', 'включено' if f['on'] else 'выключено',
        E(f['switch']), f['dec'], E(f['theme']), ''.join(video(tag, caption) for tag, caption in f['films']), rows, f['n'], E(f['title']), question, radios)


def grade(text):
    return '<td class="g g%s">%s</td>' % (text.split('.')[0] if text not in ('-', '') else 'n', E(text))


group_rows = ''.join('<tr><th scope="row">%s</th><td>%s</td>%s%s<td class="reach">%s</td></tr>' % (
    STATE_RU.get(c[0], c[0]), c[1], grade(c[3]), grade(c[5]), E(re.sub(r' *[(][^)]*[)]', '', c[6]).replace(' and ', ', ')) if len(c) > 6 else '') for c in groups)
film_rows = ''.join('<tr><td>%s</td><td>%s</td><td><code>%s</code></td>%s%s<td class="said">%s</td><td class="said">%s</td></tr>' % (
    STATE_RU.get(c[0], c[0]), STIM_RU.get(c[1], c[1]), E(c[2].strip('`')), grade(c[3]), grade(c[4]), E(c[5]), E(c[6] if len(c) > 6 else '')) for c in films)
all_row = [c for c in groups if c[0] == 'all']
mean_before = all_row[0][3] if all_row else '-'
mean_after = all_row[0][5] if all_row else '-'

tiles = [('%d' % len(R.FIXES), 'исправлений включено'), ('%d' % len(R.OFF), 'построено и выключено'), ('%d' % len(R.OPEN), 'тем осталось открытыми'),
         (closing.get('suite', '-'), 'набор сценариев'), ('%s → %s' % (mean_before, mean_after), 'средняя оценка читателей, до → после (из 5)')]
checks = ''.join('<li>%s</li>' % E(line) for line in closing.get('checks', []))

PAGE = """<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Аудит 10: живое тело</title>
<link rel="preconnect" href="https://fonts.googleapis.com">
<link href="https://fonts.googleapis.com/css2?family=IBM+Plex+Mono:wght@400;500&family=IBM+Plex+Sans:wght@400;500;600&family=IBM+Plex+Sans+Condensed:wght@600&display=swap" rel="stylesheet">
<style>
:root {
  /* A field report: one reading column, films wide, state as a pill. Olive of the uniform as the accent. */
  --paper: #f3f4ef; --card: #fbfbf8; --ink: #1d2019; --soft: #5c6156; --line: #d6d9cd; --accent: #5a6a2a;
  --on: #2f6b3a; --off: #9a6a12; --open: #9b3b2c;
  --display: "IBM Plex Sans Condensed", "Arial Narrow", sans-serif; --body: "IBM Plex Sans", "Segoe UI", sans-serif; --mono: "IBM Plex Mono", Consolas, monospace;
}
@media (prefers-color-scheme: dark) {
  :root:not([data-theme="light"]) { color-scheme: dark; --paper: #14160f; --card: #1c1f16; --ink: #e6e8dc; --soft: #a3a896; --line: #33382a; --accent: #b3c66a; --on: #7fc08a; --off: #e0b25a; --open: #e58a78; }
}
:root[data-theme="dark"] { color-scheme: dark; --paper: #14160f; --card: #1c1f16; --ink: #e6e8dc; --soft: #a3a896; --line: #33382a; --accent: #b3c66a; --on: #7fc08a; --off: #e0b25a; --open: #e58a78; }
* { box-sizing: border-box; }
body { margin: 0; background: var(--paper); color: var(--ink); font: 16px/1.55 var(--body); }
main { max-width: 1120px; margin: 0 auto; padding: 32px 20px 96px; display: flex; flex-direction: column; gap: 40px; }
h1, h2, h3 { font-family: var(--display); font-weight: 600; text-wrap: balance; margin: 0; line-height: 1.15; }
h1 { font-size: 40px; } h2 { font-size: 28px; padding-top: 8px; border-top: 2px solid var(--ink); } h3 { font-size: 21px; }
p { margin: 0; max-width: 68ch; } .lead { color: var(--soft); }
section { display: flex; flex-direction: column; gap: 16px; }
code { font: 13px var(--mono); overflow-wrap: anywhere; }
.tiles { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: 12px; }
.tile { background: var(--card); border: 1px solid var(--line); padding: 14px 16px; display: flex; flex-direction: column; gap: 4px; }
.tile b { font: 600 30px var(--display); font-variant-numeric: tabular-nums; } .tile span { color: var(--soft); font-size: 14px; }
.fix { background: var(--card); border: 1px solid var(--line); border-left: 4px solid var(--on); padding: 18px 20px; display: flex; flex-direction: column; gap: 12px; }
.fix.off { border-left-color: var(--off); }
.fix header { display: flex; flex-wrap: wrap; align-items: baseline; gap: 10px; }
.num { font: 600 21px var(--display); color: var(--soft); font-variant-numeric: tabular-nums; }
.pill { font-size: 12px; padding: 1px 8px; border: 1px solid currentColor; border-radius: 99px; } .pill.on { color: var(--on); } .pill.off { color: var(--off); }
.meta { color: var(--soft); font-size: 14px; max-width: none; }
.films { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 460px), 1fr)); gap: 12px; }
figure { margin: 0; display: flex; flex-direction: column; gap: 4px; min-width: 0; } video { width: 100%; background: #000; display: block; }
figcaption { font-size: 14px; color: var(--soft); } .halves { white-space: nowrap; }
dl { margin: 0; display: grid; grid-template-columns: 5.5em 1fr; gap: 6px 14px; } dt { color: var(--soft); font-size: 14px; padding-top: 2px; } dd { margin: 0; max-width: 72ch; }
.ask { border: 0; border-top: 1px solid var(--line); margin: 0; padding: 12px 0 0; display: flex; flex-wrap: wrap; gap: 6px 18px; align-items: center; }
.ask legend { float: left; font-weight: 600; padding: 0 18px 0 0; } .ask label { cursor: pointer; } .ask input { accent-color: var(--accent); }
.ask input:focus-visible, button:focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
.scroll { overflow-x: auto; } table { border-collapse: collapse; width: 100%; font-size: 14px; }
th, td { text-align: left; vertical-align: top; padding: 6px 10px; border-bottom: 1px solid var(--line); } thead th { color: var(--soft); font-weight: 500; }
.g { font-variant-numeric: tabular-nums; font-weight: 600; white-space: nowrap; } .g1 { color: var(--open); } .g2 { color: var(--off); } .g3, .g4, .g5 { color: var(--on); } .gn { color: var(--soft); font-weight: 400; }
.said { min-width: 260px; color: var(--soft); } .reach { color: var(--soft); }
ul.plain { margin: 0; padding-left: 20px; max-width: 76ch; display: flex; flex-direction: column; gap: 8px; }
.open { display: grid; grid-template-columns: repeat(auto-fit, minmax(min(100%, 330px), 1fr)); gap: 12px; }
.open div { background: var(--card); border: 1px solid var(--line); border-left: 4px solid var(--open); padding: 12px 14px; display: flex; flex-direction: column; gap: 4px; }
.open b { font-weight: 600; } .open small { color: var(--soft); }
.answers { position: sticky; bottom: 0; background: var(--card); border: 1px solid var(--line); padding: 10px 14px; display: flex; flex-wrap: wrap; gap: 12px; align-items: center; }
button { font: 500 15px var(--body); color: var(--paper); background: var(--accent); border: 0; padding: 8px 14px; cursor: pointer; }
#answers-text { flex: 1 1 320px; min-height: 2.6em; font: 13px var(--mono); background: var(--paper); color: var(--ink); border: 1px solid var(--line); padding: 6px 8px; resize: vertical; }
</style>
</head>
<body>
<main>
<section>
<p class="lead">DictatorSandbox · автономное окно 4 декабря 22:11 – 5 декабря 08:11</p>
<h1>Аудит 10: живое тело</h1>
<p>Независимый аудит активного рэгдолла на естественность и «живость», с исправлениями. 80 фильмов прочитали семь читателей, которые не видели ни кода, ни прежних решений; по их находкам за ночь сделано 23 исправления (и две правки к ним, найденные в закрытии), каждое за своим выключателем; 80 фильмов сняты заново и прочитаны семью новыми читателями. К каждому ниже фильм из двух половин и один вопрос.</p>
<div class="tiles">__TILES__</div>
<p class="lead">Оценки читателей: 5 = принял бы за снятого человека, 3 = правдоподобно мимоходом, 1 = явная кукла. Читатели «после» новые и тоже не видели кода; оценка одного фильма у разных читателей гуляет примерно на балл, так что верить стоит фильму, а не числу.</p>
</section>

<section id="map">
<h2>Карта поведения</h2>
<p>Строка — состояние, в котором тело застаёт воздействие. Полная карта по фильмам в конце страницы.</p>
<div class="scroll"><table><thead><tr><th>Состояние</th><th>Фильмов</th><th>До</th><th>После</th><th>Какие исправления дотягиваются (номера)</th></tr></thead><tbody>__GROUPS__</tbody></table></div>
</section>

<section id="fixes">
<h2>Исправления: оставить?</h2>
<p>Все включены в файлах настройки. Каждое выключается своим числом, без сборки.</p>
__FIXES__
</section>

<section id="off">
<h2>Построено и выключено: включить?</h2>
<p>Работает за выключателем в 0: либо ухудшало другую клетку, либо берёт больше авторитета, либо требует переделки сценариев.</p>
__OFF__
</section>

<section id="open">
<h2>Найдено и не исправлено</h2>
<div class="open">__OPEN__</div>
</section>

<section id="worse">
<h2>Что стало хуже и чем заплачено</h2>
<ul class="plain">__WORSE__</ul>
</section>

<section id="unmeasured">
<h2>Что не измерено</h2>
<ul class="plain">__UNMEASURED__</ul>
</section>

<section id="checks">
<h2>Проверки при закрытии</h2>
<ul class="plain">__CHECKS__</ul>
</section>

<section id="films">
<h2>Карта по фильмам</h2>
<p>Слова читателей оставлены как написаны, по-английски.</p>
<div class="scroll"><table><thead><tr><th>Состояние</th><th>Воздействие</th><th>Фильм</th><th>До</th><th>После</th><th>Читатель до</th><th>Читатель после</th></tr></thead><tbody>__FILMS__</tbody></table></div>
</section>

<div class="answers"><button type="button" id="copy">Скопировать ответы</button><textarea id="answers-text" readonly aria-label="Ответы для чата"></textarea></div>
</main>
<script>
(function () {
  var box = document.getElementById('answers-text');
  function gather() {
    var lines = [];
    document.querySelectorAll('fieldset.ask').forEach(function (set) {
      var picked = set.querySelector('input:checked');
      if (picked) { lines.push(set.dataset.fix + ' (' + set.dataset.title + '): ' + picked.value); }
    });
    box.value = lines.join('; ');
    try { localStorage.setItem('a10-answers', JSON.stringify(Array.prototype.map.call(document.querySelectorAll('fieldset.ask input:checked'), function (i) { return i.id; }))); } catch (e) {}
  }
  try { JSON.parse(localStorage.getItem('a10-answers') || '[]').forEach(function (id) { var i = document.getElementById(id); if (i) { i.checked = true; } }); } catch (e) {}
  document.querySelectorAll('fieldset.ask input').forEach(function (i) { i.addEventListener('change', gather); });
  document.getElementById('copy').addEventListener('click', function () {
    gather();
    var done = function () { document.getElementById('copy').textContent = 'Скопировано'; };
    if (navigator.clipboard && navigator.clipboard.writeText) { navigator.clipboard.writeText(box.value).then(done, function () { box.select(); }); } else { box.select(); }
  });
  gather();
})();
</script>
</body>
</html>
"""

keep = [('оставить', 'оставить'), ('убрать', 'убрать'), ('доработать', 'доработать')]
turn = [('включить', 'включить'), ('не включать', 'не включать'), ('доработать', 'доработать')]
page = (PAGE.replace('__TILES__', ''.join('<div class="tile"><b>%s</b><span>%s</span></div>' % (E(v), E(k)) for v, k in tiles))
        .replace('__GROUPS__', group_rows).replace('__FILMS__', film_rows)
        .replace('__FIXES__', ''.join(card(f, 'Оставить?', keep) for f in R.FIXES))
        .replace('__OFF__', ''.join(card(f, 'Включить?', turn) for f in R.OFF))
        .replace('__OPEN__', ''.join('<div><small>%s</small><b>%s</b><span>%s</span></div>' % (E(t), E(title), E(text)) for t, title, text in R.OPEN))
        .replace('__WORSE__', ''.join('<li>%s</li>' % E(x) for x in R.WORSE))
        .replace('__UNMEASURED__', ''.join('<li>%s</li>' % E(x) for x in R.UNMEASURED))
        .replace('__CHECKS__', checks or '<li>не записаны</li>'))
open(os.path.join(OUT, 'index.html'), 'w', encoding='utf-8', newline='\n').write(page)

# The repo's record, in English.
md = ['# Audit 10: the report', '',
      'The owner\'s page (in Russian, with the pair films) is made by `make_report.py` into `Saved/Films/a10_report` and published as an',
      'artifact; this file is its record in the repo. The map is `map.md`, the findings by theme `findings.md`, each fix\'s account its',
      'section of `docs/testing.md` ("Audit 10, fix N") and its row of `docs/decisions.md`.', '',
      'Readers\' mean grade of the films that could be graded: %s before, %s after (of 5). %d fixes on, %d built and at 0, %d themes open.' % (
          mean_before, mean_after, len(R.FIXES), len(R.OFF), len(R.OPEN)), '',
      '## Closing checks', ''] + ['- ' + line for line in closing.get('checks_en', ['not recorded'])] + ['',
      '## Fixes on in the files (the question to the owner: keep?)', '', '| Fix | Decision | Switch | Theme | What | Pair films under `Saved/Films` |', '| --- | --- | --- | --- | --- | --- |']
for f in R.FIXES:
    md.append('| %d | %d | `%s` | %s | %s | %s |' % (f['n'], f['dec'], f['switch'], f['theme'], f['en'], ', '.join('`%s`' % tag for tag, _ in f['films'])))
md += ['', '## Built and at 0 (the question: switch on?)', '', '| Fix | Decision | Switch | Theme | What | Pair films |', '| --- | --- | --- | --- | --- | --- |']
for f in R.OFF:
    md.append('| %d | %d | `%s` | %s | %s | %s |' % (f['n'], f['dec'], f['switch'].split(' (')[0], f['theme'], f['en'], ', '.join('`%s`' % tag for tag, _ in f['films'])))
md += ['', '## Found and not fixed, what got worse, what was not measured', '',
       'By theme in `findings.md` (the last column); the tries that were taken back are in `docs/testing.md` under each fix and in',
       'decision 342 (the neck). Worse or paid for: `fall_hurt_wall_back` passes 1 run of 5 for 5 since the neck reflex; the balance',
       'assist carries more of the weight in a calm stand (2.0 percent for 0.93) and while a kicked leg is spared (3.7 to 3.9 for 2.1 to',
       '2.3); limits moved in ten scenarios (six of a statue\'s stand, the guard\'s target step 94.1 to 96 degrees, an ankle\'s allowance 3',
       'to 3.5 degrees, 9 steps for 8, one run made 12 s long); the sweep table fails on `kick_28_back_40` as it did before the night.',
       'Not measured: anything in the headset, a session with a person, fixes 17 and 18 at 90 Hz, ensembles beyond the scenarios each',
       'of fixes 19 to 21 changed.', '']
open(os.path.join(HERE, 'report.md'), 'w', encoding='utf-8', newline='\n').write('\n'.join(md))
print('page:', os.path.join(OUT, 'index.html'), len(page), 'chars;', len(os.listdir(os.path.join(OUT, 'films'))), 'films')
