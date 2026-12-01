"""Decision 194 (the staged roll's films) in docs/decisions.md, 1 December 2026."""
import os

REPO = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
CR, LF = chr(13), chr(10)

ROW = ("| 194 | The staged roll's two film pairs (https://claude.ai/artifact/VTQfXaHULCcBMjsH9oxfUE; `getup.roll_staged`, decision 193) |"
       " **Said by the owner on 1 December 2026:** \"1 Перекат с бока на спину - отлично, выглядит естественно. 2 Ужасно, стало хуже! Он"
       " также вытягивает левую ногу и левую руку и при этом дёргается в таком положении несколько раз. И сами подъёмы можно замедлить в"
       " 1.5-2 раза\" (\"1, the roll from the side onto the back: excellent, looks natural. 2, terrible, it got worse! It still stretches out"
       " its left leg and left arm and jerks several times in that position. And the get-ups themselves can be slowed down 1.5 to 2 times\")."
       " The staged roll onto the back taken; onto the front not. To do: a body on its side rolls onto its back by the staged roll (no roll"
       " onto the front), and the get-up's pace 1.5 to 2 times slower (`getup.rate` 0.75 today), each on a film of two halves |")


def main():
    path = os.path.join(REPO, 'docs', 'decisions.md')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    nl = CR + LF if CR + LF in text else LF
    lines = text.split(nl)
    at = [i for i, l in enumerate(lines) if l.startswith('| 193 |')]
    assert len(at) == 1 and not any(l.startswith('| 194 |') for l in lines)
    lines[at[0] + 1:at[0] + 1] = [ROW]
    out = nl.join(lines)
    assert len(out) > len(text)
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(out)
    print('row 194 written')


if __name__ == '__main__':
    main()
