"""Decision 193 (L8's session: the get-ups) in docs/decisions.md, 1 December 2026."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

ROW = ("| 193 | L8, the owner's session in the headset (1 December 2026, 10:05 to 10:15, seven takes) and the three videos of get-ups after it"
       " (https://claude.ai/artifact/UxmMFP9MgjJeEuuqTKEYun) |"
       " **Said by the owner on 1 December 2026:** of the session, \"в целом всё ок, кроме подъёмов - некоторые подъёмы выглядят очень"
       " неестественно, тело странно дёргается и затем встаёт\" (\"on the whole all is ok but the get-ups: some look very unnatural, the body"
       " jerks strangely and then stands\"); of the videos: \"подъёмы с перекатами выглядят неестественно. Перекат с бока на спину слишком резкий"
       " и быстрый, нужно раза в 2-3 медленнее и без рывка в начале. Перекат с бока на живот тоже выглядит неестественно, как манекен и тоже"
       " резкий. Тоже нужно в 2-3 раза медленнее! А левая рука зачем-то поднята вверх, хотя она должна служить опорой при подъёме с живота."
       " Подъём с живота без переката более-менее ок, но есть странный рывок всего тела (особенно заметно в ногах ближе к тазу) в первую"
       " секунду, когда тело лежит, как будто мышцы резко сократились и расслабились\" (\"the get-ups with rolls look unnatural. The roll from"
       " the side onto the back is too abrupt and fast: two or three times slower and without the jerk at its start. The roll from the side"
       " onto the front looks unnatural too, like a mannequin, and abrupt: two or three times slower! And the left arm is raised up for no"
       " reason, where it should be a support for getting up from the front. The get-up from the front without a roll is more or less ok, but"
       " there is a strange jerk of the whole body (most seen in the legs near the pelvis) in the first second while the body lies, as if the"
       " muscles sharply contracted and relaxed\"). Of the session's 16 attempts 12 began with a roll from a side; a roll from 82 to 45"
       " degrees takes 0.6 to 0.8 s. **To do (L6 again):** a roll that puts its supports on the floor first (onto the front the upper hand's"
       " palm before the chest and the upper knee forward; onto the back the same backward) and turns the trunk over them, 2 to 3 times"
       " slower and without a jerk at its start; and the clip's first second without the whole body's twitch. The rest of L8: the table was"
       " not in the session (the default scene has no furniture) |")


def main():
    path = os.path.join(REPO, 'docs', 'decisions.md')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    lines = text.split(nl)
    at = [i for i, l in enumerate(lines) if l.startswith('| 192 |')]
    assert len(at) == 1 and not any(l.startswith('| 193 |') for l in lines)
    lines[at[0] + 1:at[0] + 1] = [ROW]
    out = nl.join(lines)
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('row 193 written')


if __name__ == '__main__':
    main()
