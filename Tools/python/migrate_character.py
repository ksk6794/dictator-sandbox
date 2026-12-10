"""AQ-25: the scenarios that name the default character's meshes, physics asset and grooms name it instead ("character": "default").

    python Tools/python/migrate_character.py [--check] <files...>

A body is rewritten only when what it names is what Specs/characters/default.json resolves to, but for the clothes left off (a face
filmed bare: "clothes": false) or the physics asset left out (the mesh's own: "physics_asset": ""). The rest of the file's text stays
as it was to the byte; every rewritten file is parsed again and held to the body it had. Prints what it did; exit code 1 if a file
it was given could not be rewritten.
"""
import io, json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def manifest(name):
    with open(os.path.join(ROOT, 'Specs', 'characters', name + '.json'), encoding='utf-8') as f:
        return json.load(f)


def resolve_default():
    named = manifest('default')
    base = dict(manifest(named['character']))
    base.update({k: v for k, v in named.items() if k != 'character'})
    return base


def value_end(text, i):
    """The end of the JSON value starting at i."""
    c = text[i]
    if c == '"':
        j = i + 1
        while text[j] != '"':
            j += 2 if text[j] == '\\' else 1
        return j + 1
    if c in '[{':
        depth = 0
        j = i
        while True:
            ch = text[j]
            if ch == '"':
                j = value_end(text, j)
                continue
            if ch in '[{':
                depth += 1
            elif ch in ']}':
                depth -= 1
                if depth == 0:
                    return j + 1
            j += 1
    m = re.compile(r'[^,\]}\s]+').match(text, i)
    return m.end()


def body_span(text):
    m = re.search(r'"body"\s*:\s*\{', text)
    start = m.end() - 1
    return start, value_end(text, start)


def members(text, start, end):
    """(key, key_start, value_start, value_end) of the object text[start:end]."""
    out = []
    i = start + 1
    key_re = re.compile(r'\s*"([^"]+)"\s*:\s*')
    while True:
        m = key_re.match(text, i)
        if not m or m.start(1) - 1 >= end:
            break
        v = m.end()
        e = value_end(text, v)
        out.append((m.group(1), m.start(1) - 1, v, e))
        c = re.compile(r'\s*,').match(text, e)
        if not c:
            break
        i = c.end()
    return out


def rewrite(text, default):
    data = json.loads(text)
    body = data.get('body', {})
    face = default['face']
    if body.get('mesh') != default['mesh'] or body.get('attached_grooms') != default['grooms']:
        return None, 'not the default character'
    extra = []
    meshes = body.get('attached_meshes')
    if meshes == [face] + default['clothes']:
        pass
    elif meshes == [face]:
        extra.append('"clothes": false')
    else:
        return None, 'other attached meshes'
    if 'physics_asset' not in body:
        extra.append('"physics_asset": ""')
    elif body['physics_asset'] != default['physics_asset']:
        return None, 'another physics asset'
    start, end = body_span(text)
    found = {k: (ks, vs, ve) for k, ks, vs, ve in members(text, start, end)}
    names = ['mesh', 'physics_asset', 'attached_grooms', 'attached_meshes']
    present = sorted((found[k] for k in names if k in found), key=lambda x: x[0])
    first = present[0][0]
    # cut each member with what separates it from the next one; the first's place takes the character
    pieces = []
    last = start
    for ks, vs, ve in present:
        pieces.append((last, ks))
        sep = re.compile(r'\s*,\s*').match(text, ve)
        last = sep.end() if sep else ve
    new = text[:start]
    for idx, (a, b) in enumerate(pieces):
        new += text[a:b]
        if idx == 0:
            # on a line of its own, indented as the member it takes the place of
            lead = re.search(r'[\s]*$', text[start + 1:b]).group(0) or ' '
            new += (',' + lead).join(['"character": "default"'] + extra) + ',' + lead
    new += text[last:]
    after = json.loads(new)
    want = dict(data)
    want_body = {k: v for k, v in body.items() if k not in names}
    got_body = dict(after['body'])
    if got_body.pop('character') != 'default':
        return None, 'lost the character'
    got_body.pop('clothes', None)
    if got_body.get('physics_asset') == '' and 'physics_asset' not in body:
        got_body.pop('physics_asset')
    rest_same = {k: v for k, v in after.items() if k != 'body'} == {k: v for k, v in data.items() if k != 'body'}
    if got_body != want_body or not rest_same:
        return None, 'the rewrite would change the file'
    return new, 'ok' + ''.join(' ' + e for e in extra)


def main(argv):
    check = '--check' in argv
    files = [a for a in argv if a != '--check']
    default = resolve_default()
    failed = 0
    done = 0
    for path in files:
        with io.open(path, encoding='utf-8', newline='') as f:
            text = f.read()
        if '"character"' in text:
            continue
        new, why = rewrite(text, default)
        if new is None:
            print('left %s: %s' % (path, why))
            if why not in ('not the default character',):
                failed += 1
            continue
        done += 1
        if not check:
            with io.open(path, 'w', encoding='utf-8', newline='') as f:
                f.write(new)
        if why != 'ok':
            print('%s: %s' % (path, why))
    print('MIGRATE %s: %d file(s) %s, %d left that could not be' % ('CHECK' if check else 'OK', done, 'to rewrite' if check else 'rewritten', failed))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
