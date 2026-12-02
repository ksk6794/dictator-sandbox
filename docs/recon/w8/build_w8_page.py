"""The eighth window's morning page: every film of the window, one question under each. Saved/Recon/w8/w8_morning.html.
   python -I docs/recon/w8/build_w8_page.py"""
import base64
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
FILMS_DIR = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'films')
OUT = os.path.join(REPO, 'Saved', 'Recon', 'w8', 'w8_morning.html')
NL = chr(10)

HEAD = """<title>Окно 8: мягкое тело</title>
<meta name="claude:viewport-fit-sides" content="cover">
<style>
/* Layout: one column of video cards in three groups under a short lead; utilitarian, readable on a phone. */
:root {
  --bg: #f3f4f1; --fg: #1c2119; --muted: #5b6455; --card: #ffffff; --line: #d6dbd0; --accent: #4f6b2a; --on: #2f6b3a; --zero: #8a6a1f;
  --body: "Inter", system-ui, sans-serif; --head: "Space Grotesk", "Inter", system-ui, sans-serif; --mono: ui-monospace, Consolas, monospace;
}
@media (prefers-color-scheme: dark) { :root:not([data-theme="light"]) {
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; --on: #8fd19a; --zero: #e0b85c; color-scheme: dark } }
:root[data-theme="dark"] {
  --bg: #161a14; --fg: #e4e9dd; --muted: #a2ab98; --card: #1f251c; --line: #343c2f; --accent: #a9c97a; --on: #8fd19a; --zero: #e0b85c; color-scheme: dark }
body { background: var(--bg); color: var(--fg); font-family: var(--body); font-size: 15px; line-height: 1.5;
  padding-left: max(16px, env(safe-area-inset-left, 0px)); padding-right: max(16px, env(safe-area-inset-right, 0px)); padding-block: 24px 48px; }
main { max-width: 760px; margin: 0 auto; display: grid; gap: 22px; }
h1, h2, h3 { font-family: var(--head); text-wrap: balance; margin: 0; }
h1 { font-size: 1.5rem; } h2 { font-size: 1.2rem; margin-top: 10px; } h3 { font-size: 1.02rem; }
.lead { background: var(--card); border: 1px solid var(--line); border-radius: 10px; padding: 16px 18px; display: grid; gap: 8px; }
.film { display: grid; gap: 8px; min-width: 0; }
.num { color: var(--accent); font-family: var(--head); margin-right: 8px; }
.tag { display: inline-block; font-size: 0.75rem; letter-spacing: 0.04em; text-transform: uppercase; padding: 1px 8px; border-radius: 999px; border: 1px solid currentColor; margin-left: 8px; vertical-align: 2px; }
.tag.on { color: var(--on); } .tag.zero { color: var(--zero); }
video { width: 100%; max-width: 100%; border-radius: 6px; background: #000; }
p { margin: 0; } .muted { color: var(--muted); } .ask { font-weight: 600; }
code { font-family: var(--mono); font-size: 0.86em; overflow-wrap: anywhere; }
.wrap { overflow-x: auto; }
table { border-collapse: collapse; font-variant-numeric: tabular-nums; font-size: 0.92rem; }
th, td { border-bottom: 1px solid var(--line); padding: 4px 10px; text-align: left; }
</style>
"""

ON = '<span class="tag on">включено мной</span>'
ZERO = '<span class="tag zero">при 0</span>'

GROUPS = [
    ('Включено за окно (откат: git revert коммита 319b237)', [
        ('w8_hinge_knee_out', 'Пинок 4 м/с снаружи по левому колену' + ON,
         'Таблица пинков нашла дефект: при пинке снаружи цель бедра опорной ноги переворачивалась на 168–171° за кадр (рывок команды '
         '592–636 Н·м при границе 439). Смотрите на левую ногу около 3,1–3,4 с: слева она смазана рывком, справа нет. Исход тот же '
         '(тело переступает и стоит). Все таблицы — цифра в цифру прежние, ни один хэш набора не сдвинулся.'),
        ('w8_hinge_shin_out', 'Пинок 7 м/с снаружи по левой голени' + ON,
         'То же исправление на другом пинке; здесь тело падает в обеих половинах, как и раньше. Слева нога в первые 0,2 с после удара '
         'дёргается, справа нет.'),
    ]),
    ('Сделано и оставлено при 0 — нужен ваш глаз', [
        ('w8_soft_yank', 'Мягкие руки и шея (R4): рывок за руку' + ZERO,
         'Справа руки 20 Н·м/рад, кисть и шея как у человека (запястье 10, шея 24), пределы моментов предплечья и кисти человеческие, '
         'только пока тело стоит. Я не вижу разницы: руку и так ведёт рывок, тело падает в обеих половинах. При этом 12 сценариев '
         'перескакивают свои пороги. Мягкость, по вашему решению 103, ощущается рукой — в шлеме.'),
        ('w8_soft_chest30', 'Мягкие руки и шея: толчок 30 Н·с в грудь' + ZERO,
         'Те же значения. После толчка руки идут туда, куда их ставит стратегия равновесия, а не болтаются, поэтому мягкость не видна.'),
        ('w8_led_along', 'Тело ведут за запястье 2 м со скоростью 1 м/с (C29)' + ZERO,
         'Справа тело «ведётся» тягой: первый шаг левой ногой в сторону тяги, а не правой крест-накрест за спину. Но шаги не успевают '
         'за рукой, и оно падает, как и сейчас; а сценарий, где его тянут и отпускают, справа начинает падать. Причина одна: пока тело '
         'стоит, его держат пружины мира (assist), а в шаге — нет. Нужна отдельная часть: assist как моменты ног.'),
        ('w8_sweep_speed', 'Правило подсечки по скорости ноги (FR-46): пинок снаружи по колену, 4 м/с (слева) и 7 м/с (справа)' + ZERO,
         'Обе половины с правилом: нагруженная нога, сбитая сбоку ногой игрока быстрее 5 м/с, выбита из-под тела. Слабый пинок (4 м/с) — '
         'тело спотыкается и стоит, сильный (7 м/с) — нога уходит, тело садится и падает назад; без правила оба раза оно переступает и стоит. '
         'По сумме импульса так не различить: нога игрока продавливает ногу и даёт 129–204 Н·с на любой скорости. Ваше решение 43 было «без порога», '
         'поэтому правило при 0.'),
    ]),
    ('Сегодняшние пинки для вашей таблицы (C30, решение 43)', [
        ('w8_kick_front', 'Пинок 7 м/с по голени спереди (слева) и изнутри (справа)',
         'Сейчас оба: тело переступает 2–4 раза и стоит. Ни один пинок спереди или изнутри не валит, даже 10 м/с.'),
        ('w8_kick_back', 'Пинок 7 м/с сзади по икре (слева) и под колено (справа)',
         'Сейчас оба валят (колено сзади — ваше правило FR-64).'),
    ]),
    ('Для понимания R4: что делает опора мира (ничего не включено)', [
        ('w8_hold', 'Толчок 80 Н·с в грудь: сейчас (слева) и без опоры таза в шатании (справа)',
         'Пока тело шатается, мир держит его таз прямо (до 150 Н·м) — последнее исключение из правила «никакой власти мира», '
         'которое R4 должен заменить. Без неё (справа) корпус сначала наклоняется вперёд, потом перехлёстывает назад через бёдра, '
         'ноги расходятся в стороны, и тело садится назад. За ночь я перепробовал жёсткие и демпфированные ноги, быстрые и длинные '
         'шаги, выпрямление таза бёдрами, руки, точку захвата с вращением тела: ни одно не заменяет опору при 80 Н·с; при 30 Н·с '
         'всё вместе убирает 4 падения из 6. Подъёмам опора не нужна: 150 падений на трёх сидах встают и без неё. Нужна она ударам: '
         'при 80 Н·с без неё падают 31 из 40 вместо 14. Держать её только после удара хуже, чем не держать вовсе: снятая посреди шатания, '
         'она отпускает тело, которое на неё опиралось.',
         'Понятно, что делает опора?'),
        ('w8_lunge', 'Спокойный шаг назад на 50 см, без всякого удара: сейчас (слева) и без опоры (справа), вид спереди',
         'Главная находка ночи. Без опоры тело не может сделать даже собственный шаг в полметра: на таблице из 24 шагов '
         '(8 направлений, 40, 50 и 58 см) без опоры падают 0, 7 и 6 из 8, с опорой — 1, 0 и 0. Перенос веса есть, нога поднимается, '
         'и пока тело переходит на новую ногу, корпус заваливается в сторону поднятой ноги; стопа встаёт на 20–36 см ближе цели. '
         'Короткие шаги по 20 см даже с медленным махом (0,9 с) без опоры стоят. Значит, ловить удары без опоры бессмысленно, '
         'пока тело не умеет само перейти на ногу, поставленную далеко. Под утро нашлась первая причина: стопа отрывается, когда на '
         'опорной ноге лишь 64% веса и центр масс на 4,5 см вне её (перенос веса судится по точке захвата, а она опережает тело). '
         'Если ждать, пока над стопой окажется сам центр масс (переключатель при 0), падений без опоры 9 из 24 вместо 13 — треть, не всё.',
         'План следующей части R4: (0) собственный длинный шаг без опоры (мерило — эта таблица шагов), потом (1) шаги, которые ловят '
         'удар 80 Н·с, потом снять опору целиком. Годится?'),
    ]),
]

KICKS = [('2 м/с', '2', '6', '0'), ('4 м/с', '0', '7', '1'), ('7 м/с', '0', '5', '3'), ('10 м/с', '0', '6', '2')]


def video(tag):
    with open(os.path.join(FILMS_DIR, tag + '.mp4'), 'rb') as handle:
        data = base64.b64encode(handle.read()).decode('ascii')
    return '<video controls muted playsinline preload="metadata" src="data:video/mp4;base64,' + data + '"></video>'


def main():
    parts = [HEAD, '<main>', '<h1>Окно 8: мягкое тело (R4) и пинки по ногам</h1>',
             '<section class="lead"><p>За ночь: мягкие руки и шея, тело, ведомое тягой, мягкие ноги и опора на ногах вместо пружин мира '
             'построены за выключателями и измерены. На этом теле мягкость пружин на фильмах не видна и переворачивает пороговые '
             'сценарии, а шаги без опоры мира не ловят тело, поэтому всё это оставлено при 0. Включено одно исправление: колено при '
             'пинке снаружи. Новый инструмент — таблица пинков. На десктопе появились шлепок (Z) и толчок (X).</p>'
             '<p class="muted">В каждом видео одна и та же сцена, та же камера, реальное время. Под каждым один вопрос.</p></section>']
    index = 0
    for title, films in GROUPS:
        parts.append('<h2>' + title + '</h2>')
        for film in films:
            tag, head, text = film[:3]
            index += 1
            parts.append('<section class="film"><h3><span class="num">' + str(index) + '</span>' + head + '</h3>')
            parts.append(video(tag))
            ask = film[3] if len(film) > 3 else ('Годится?' if 'kick_' not in tag else 'Годится, или такой пинок должен валить?')
            parts.append('<p>' + text + '</p><p class="ask">' + ask + '</p></section>')
    parts.append('<h2>Таблица пинков сегодня</h2>')
    parts.append('<section class="lead"><p>32 пинка в левую ногу: голень (28 см) и колено (47 см), спереди, сзади, снаружи, изнутри, по 8 на каждую '
                 'скорость, <code>Tools\\kick-table.ps1</code>. Исходы — механика, без правила подсечки.</p><div class="wrap"><table>'
                 '<tr><th>Скорость</th><th>устоял</th><th>шагнул</th><th>упал</th></tr>' +
                 ''.join('<tr><td>' + a + '</td><td>' + b + '</td><td>' + c + '</td><td>' + d + '</td></tr>' for a, b, c, d in KICKS) +
                 '</table></div><p class="muted">Падает: сзади по икре (от 4 м/с) и под колено (от 7 м/с), по голени снаружи на 7 м/с. Не падает: спереди и изнутри. Нога игрока продавливает 10 см сквозь ногу и приносит 39–204 Н·с.</p></section>')
    parts.append('<h2>Сессия в шлеме (L8, вторая): что попробовать</h2>')
    parts.append('<section class="lead">'
                 '<p><b>1. Тело как сейчас</b> (с коленом решения 222): <code>Tools\\play.ps1 -VR -Grab</code>. Пнуть кнопкой Y по ноге сбоку на уровне колена: '
                 'должно переступить и устоять, нога не дёргается рывком. Схватить за запястье и дёрнуть: рука подаётся первой, сильный рывок валит.</p>'
                 '<p><b>2. Набор R4 «для руки»</b>: толкнуть рукой предплечье и голову, схватить кисть — мягче, чем сейчас; ударить — на секунду тело «собирается» и '
                 'становится твёрже. <code>Tools\\play.ps1 -VR -Grab -Tune "tone.upright_only=1,tone.standing.neck=1,tone.standing.arms=1,tone.relaxed.neck.stiffness=0.6,tone.relaxed.arms.stiffness=0.5,tone.relaxed_joints.hand.stiffness=0.27,tone.relaxed_joints.hand.damping=0.27,tone.relaxed_joints.hand.max_torque=0.33,tone.relaxed_joints.lowerarm.max_torque=0.68,tone.braced.arms.stiffness=2.5,tone.braced.neck.stiffness=1.5,tone.braced.spine.stiffness=1.3,tone.brace_from_ns=10"</code></p>'
                 '<p><b>3. Правило подсечки по скорости</b>: добавьте к команде <code>-Tune "reactions.sweep_fell_from_mps=5"</code>. Пинок Y всегда идёт '
                 'со скоростью 8 м/с, поэтому любой пинок сбоку по нагруженной ноге будет валить; слабый пинок в шлеме дать нечем (на десктопе тоже).</p>'
                 '<p><b>4. Восприятие</b> (C12): <code>Tools\\play.ps1 -VR -Grab -Perception</code>. На ваших записях 42 из 53 «предвосхищений удара» '
                 'не кончались ударом: тело вздрагивает, когда рука просто рядом с лицом. Добавьте <code>-Tune "perception.anticipate_near=0"</code> — '
                 'вздрагиваний меньше, но и перед настоящим ударом реже.</p>'
                 '<p class="muted">На десктопе теперь есть шлепок (Z) и толчок (X, удерживать).</p></section>')
    parts.append('</main>')
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, 'w', encoding='utf-8') as handle:
        handle.write(NL.join(parts))
    print('PAGE OK: ' + OUT + ' (' + str(os.path.getsize(OUT)) + ' bytes)')


main()
