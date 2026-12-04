# Audit 10: adds a row to the decisions' register, rows to the tuning README and an entry to the journal, as text.
# Used by the night's edit scripts; a journal entry's times come from the clock in the call that writes it.
import datetime
import io
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def _read(path):
    return io.open(os.path.join(ROOT, path), encoding='utf-8', newline='').read()


def _write(path, text):
    io.open(os.path.join(ROOT, path), 'w', encoding='utf-8', newline='').write(text)


def _eol(text):
    return '\r\n' if '\r\n' in text else '\n'


def next_decision():
    text = _read('docs/decisions.md')
    head = text[:text.index("## The natural-body track's own decisions")]
    return max(int(n) for n in re.findall(r'(?m)^\| (\d+) \|', head)) + 1


def add_decision(body):
    """Adds the next row of the register; returns its number. body: the row's text without the number."""
    text = _read('docs/decisions.md')
    eol = _eol(text)
    number = next_decision()
    mark = eol + eol + "## The natural-body track's own decisions"
    at = text.index(mark)
    text = text[:at] + eol + '| %d | %s |' % (number, body.strip().replace('\n', ' ')) + text[at:]
    _write('docs/decisions.md', text)
    return number


def add_readme_rows(rows, before_head='## Poses of the body (`poses.json`)'):
    """rows: [(names, unit, meaning)], added at the end of the table before the given head of Config/Tuning/README.md."""
    text = _read('Config/Tuning/README.md')
    eol = _eol(text)
    at = text.index(before_head)
    # After the last row of the last table before the head (text may stand between the table and the head).
    lines = text[:at].split(eol)
    last = max(index for index, line in enumerate(lines) if line.startswith('|'))
    added = ['| %s | %s | %s |' % (names, unit, meaning.strip().replace('\n', ' ')) for names, unit, meaning in rows]
    text = eol.join(lines[:last + 1] + added + lines[last + 1:]) + text[at:]
    _write('Config/Tuning/README.md', text)


def add_journal(title, body, started=None):
    """Adds an entry at the end of docs/testing.md; its head carries the date and the clock's time now (from `started`, 'HH:MM', if given)."""
    text = _read('docs/testing.md')
    eol = _eol(text)
    now = datetime.datetime.now()
    when = '%d %s %d, %s' % (now.day, now.strftime('%B'), now.year, ('%s to ' % started if started else '') + now.strftime('%H:%M'))
    entry = '## %s (%s)' % (title, when) + '\n\n' + body.strip() + '\n'
    text = text.rstrip('\r\n') + eol + eol + entry.replace('\n', eol)
    _write('docs/testing.md', text)
