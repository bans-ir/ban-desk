#!/usr/bin/env python3
"""Merge an upstream CrossDesk revision into BanDesk.

    python3 scripts/bandesk/sync_upstream.py <upstream-ref>

A plain merge conflicts on every line where BanDesk only renamed the product or
mirrored the layout for Persian. This applies those same edits to the upstream
side first, so that only real conflicts remain. The merge is left uncommitted.

Exit status: 0 clean, 3 conflicts left to resolve by hand, anything else: error.
"""
import collections
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

RTL_TEXT = (' horizontal-alignment: UiDirection.rtl ? TextHorizontalAlignment.right'
            ' : TextHorizontalAlignment.left;')
RTL_RIGHT = ('horizontal-alignment: UiDirection.rtl ? TextHorizontalAlignment.left'
             ' : TextHorizontalAlignment.right;')
# Not shipped by BanDesk, or rewritten for it: keep our side of a real conflict.
KEEP_OURS = re.compile(r'^(README|docs/|plugins/|apps/(android|ios|harmony|mcp|web|cli)/|\.github/'
                       r'|apps/desktop/resources/release-notes\.json$|apps/desktop/xmake/options\.lua$'
                       r'|localization/(generate\.py|README\.md)$'
                       # Language tables: BanDesk ships Persian and English only.
                       r'|apps/desktop/src/gui/assets/localization/(localization|system_language)\.h$'
                       r'|apps/desktop/src/gui/ui/device_strings\.slint$'
                       r'|apps/desktop/src/config_center/config_center\.h$'
                       r'|apps/desktop/src/platform/linux/headless/headless_settings\.cpp$)')
UNSHIPPED = re.compile(r'^(README|docs/|plugins/|apps/(android|ios|harmony|mcp|web)/|deps/)')
GENERATED = {'apps/desktop/src/gui/assets/localization/localization_data.h',
             'apps/desktop/scripts/windows/installer_languages.nsh',
             'apps/desktop/scripts/windows/repair_languages.cmd.in'}
# Upstream writes Chinese and English into the source of these files instead of
# using the catalog. persian.json maps the Chinese to Persian.
INLINE = {'apps/desktop/src/gui/ui/file_browser.slint',
          'apps/desktop/src/gui/features/file_transfer/file_browser_window.cpp',
          'apps/desktop/src/gui/features/file_transfer/file_browser_window.h'}
PERSIAN = Path(__file__).resolve().with_name('persian.json')
CATALOG = 'localization/catalog.json'
CODE = re.compile(r'\.(c|cc|cpp|h|hpp|m|mm|slint|ts|js|java|ets|swift)$')
TOKEN = re.compile(r'\w*crossdesk\w*', re.I)


def git(*args, check=True, data=None):
    result = subprocess.run(['git', *args], input=data, capture_output=True)
    if check and result.returncode:
        sys.exit(f'git {" ".join(args[:4])}: {result.stderr.decode(errors="replace")}')
    return result.stdout


class Blobs:
    """Reads file contents through one git process; starting one per file is slow."""
    def __init__(self):
        self.process = subprocess.Popen(['git', 'cat-file', '--batch'], stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE)

    def __call__(self, ref, path):
        self.process.stdin.write(f'{ref}:{path}\n'.encode())
        self.process.stdin.flush()
        header = self.process.stdout.readline().decode()
        if not re.fullmatch(r'\w+ blob \d+\n', header):
            sys.exit(f'Cannot read {ref}:{path}: {header}')
        data = self.process.stdout.read(int(header.split()[2]))
        self.process.stdout.read(1)
        return data


def swap(token):
    return token.replace('CrossDesk', 'BanDesk').replace('crossdesk', 'bandesk')


class Rules:
    def __init__(self):
        def tokens(word):
            out = git('grep', '-hIioE', rf'\w*{word}\w*', 'HEAD', '--', 'apps/desktop', 'libs',
                      'apps/cli', 'xmake.lua', check=False)
            return set(out.decode('utf-8', 'replace').split('\n'))
        self.kept, self.renamed = tokens('crossdesk'), tokens('bandesk')

    def brand(self, line, path):
        if not re.search('crossdesk', line, re.I):
            return line
        if re.search('[\u4e00-\u9fff]', line):
            return line  # Chinese text is a catalog key; it must match upstream.
        code = CODE.search(path)

        def replace(match):
            token, before, after = match.group(), line[:match.start()], line[match.end():]
            if 'CROSSDESK' in token or token.startswith(('crossdesk_wire', 'crossdesk_ui')):
                return token
            if after.startswith('::') or re.search(r'(namespace |kunkundi/|cn/|#include.*)$', before):
                return token
            if after.startswith('.cn'):
                return token  # Upstream's own servers: never guess a replacement.
            quoted = len(re.findall(r'(?<!\\)"', before)) % 2 == 1
            # Signed protocol labels ("crossdesk.device-login.v1"): the server and
            # other clients check the exact text.
            if quoted and re.match(r'(\.[\w-]+)*\.(v\d+)?"', after):
                return token
            if token in ('crossdesk', 'CrossDesk'):
                return swap(token) if quoted or not code else token
            in_ours, in_brand = token in self.kept, swap(token) in self.renamed
            if in_ours != in_brand:
                return swap(token) if in_brand else token
            return swap(token) if quoted or not code else token
        line = TOKEN.sub(replace, line)
        return re.sub(r'\b(?:cn|org)\.bandesk\b', 'ir.bans.bandesk', line)


def plain(line):
    """A line without the edits BanDesk makes mechanically."""
    line = line.replace(RTL_TEXT, '')
    line = re.sub(r'UiDirection\.mx\(parent\.width, self\.width, (.*?)\);', r'\1;', line)
    line = line.replace(RTL_RIGHT, 'horizontal-alignment: right;')
    line = re.sub(r'ir\.bans\.bandesk', 'xx.crossdesk', line, flags=re.I)
    line = re.sub(r'\b(cn|org)\.crossdesk', 'xx.crossdesk', line)
    return re.sub('bandesk|crossdesk', 'crossdesk', line, flags=re.I).rstrip()


def hunks(old, new, tmp):
    a, b = tmp / 'a', tmp / 'b'
    a.write_bytes('\n'.join(old).encode() + b'\n')
    b.write_bytes('\n'.join(new).encode() + b'\n')
    out = subprocess.run(['git', 'diff', '--no-index', '--histogram', '-U0', str(a), str(b)],
                         capture_output=True).stdout.decode('utf-8', 'replace')
    result = []
    for m in re.finditer(r'^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@', out, re.M):
        i, n, j, k = (int(m[1]), int(m[2] or 1), int(m[3]), int(m[4] or 1))
        result.append((i - 1 if n else i, n, j - 1 if k else j, k))
    return result


def equal_pairs(old, new, tmp):
    i = j = 0
    for a, n, b, k in hunks(old, new, tmp) + [(len(old), 0, len(new), 0)]:
        while i < a and j < b:
            yield i, j
            i, j = i + 1, j + 1
        i, j = a + n, b + k


def mirror(lines, index):
    line = lines[index]
    if line.lstrip().startswith('//'):
        return line
    if re.search(r'\bText \{', line) and 'horizontal-alignment' not in line:
        depth, body = 0, ''
        for text in lines[index:index + 40]:
            body += text
            depth += text.count('{') - text.count('}')
            if depth <= 0:
                break
        if 'horizontal-alignment' not in body:
            line = re.sub(r'\bText \{', lambda m: m.group() + RTL_TEXT, line, count=1)
    line = line.replace('horizontal-alignment: right;', RTL_RIGHT)
    # A width that reads self.x would loop with the mirrored x, which reads the
    # width: use the left offset itself.
    if re.search(r'\bwidth: [^;]*\bself\.x\b', line):
        for text in [line] + lines[max(0, index - 3):index][::-1]:
            left = re.search(r'(?:^\s*|\{ )x: ([^;{}]+);', text)
            if left:
                if 'UiDirection' not in left[1] and not re.search(r'\.x\b|absolute|mouse', left[1]):
                    line = re.sub(r'(\bwidth: [^;]*;)',
                                  lambda m: re.sub(r'\bself\.x\b', lambda _: f'({left[1]})', m[1]),
                                  line, count=1)
                break
            if '{' in text or '}' in text:
                break
    match = re.search(r'(^\s*|\{ )x: ([^;{}]+);', line)
    if match and 'UiDirection' not in match[2] and not re.search(r'\.x\b|absolute|mouse', match[2]):
        line = (line[:match.start(2)] + f'UiDirection.mx(parent.width, self.width, {match[2]})'
                + line[match.end(2):])
    return line


def persian(lines, table, missing):
    result = []
    for line in lines:
        inline = re.search(r'\bTr\(|\bchinese \?', line)
        line = re.sub(r'\b(set_)?chinese\b', r'\1persian', line)
        if inline:
            for chinese, text in table:
                line = line.replace(chinese if '"' in chinese else f'"{chinese}"',
                                    text if '"' in chinese else f'"{text}"')
            missing |= {x for x in re.findall(r'(?:Tr\(|\? )"([^"]*[\u4e00-\u9fff][^"]*)"', line)}
        result.append(line)
    return result


def adapt(base, ours, theirs, path, rules, tmp):
    """Return base and theirs with BanDesk's mechanical edits applied."""
    adapted = list(base)
    for i, j in equal_pairs([plain(x) for x in base], [plain(x) for x in ours], tmp):
        adapted[i] = ours[j]
    result = [None] * len(theirs)
    for i, j in equal_pairs(base, theirs, tmp):
        result[j] = adapted[i]
    rtl = path.endswith('.slint') and any('ui_direction.slint' in x for x in ours)
    for j, line in enumerate(theirs):
        if result[j] is None:
            text = mirror(theirs, j) if rtl and not path.endswith('stream_window.slint') else line
            result[j] = rules.brand(text, path)
    return adapted, result


def merge_catalog(base, ours, theirs, rules):
    base, ours, theirs = (json.loads(x) for x in (base, ours, theirs))
    pending, strings = [], {}
    for key, value in theirs['strings'].items():
        old, mine = base['strings'].get(key), ours['strings'].get(key)
        english = value['en'].replace('CrossDesk', 'BanDesk')
        if mine and old and old['en'] == value['en']:
            strings[key] = mine
            continue
        persian = mine['fa'] if mine and mine['en'] == english else None
        if persian is None:
            pending.append(key)
        strings[key] = {'fa': persian or english, 'en': english}
    for key, value in ours['strings'].items():
        if key not in base['strings']:
            strings.setdefault(key, value)
    result = dict(theirs, languages=ours['languages'], strings=strings)
    for name, values in ours['platforms'].items():
        known = set(base['platforms'][name])
        target = result['platforms'][name]
        target += [x for x in values if x not in known and x not in target]
    return (json.dumps(result, ensure_ascii=False, indent=2) + '\n').encode(), pending


def main():
    upstream = sys.argv[1]
    os.chdir(git('rev-parse', '--show-toplevel').decode().strip())
    if git('status', '--porcelain', '--untracked-files=no').strip():
        sys.exit('The working tree has changes; commit them first.')
    base = git('merge-base', 'HEAD', upstream).decode().strip()
    if base == git('rev-parse', upstream + '^{commit}').decode().strip():
        print('Already up to date')
        return 0
    rules, show = Rules(), Blobs()
    head, add, remove, restore = git('rev-parse', 'HEAD').decode().strip(), [], [], []
    modes = {}
    for entry in git('ls-tree', '-r', '-z', upstream).decode().split('\0'):
        if entry:
            info, name = entry.split('\t')
            modes[name] = info.split()
    renames = {}
    for line in git('diff', '-M40', '--diff-filter=R', '--name-status', base, 'HEAD').decode().splitlines():
        _, old, new = line.split('\t')
        renames[old] = new
    ours_files = set(git('ls-tree', '-r', '--name-only', '-z', 'HEAD').decode().split('\0'))
    subprocess.run(['git', '-c', 'merge.conflictStyle=merge', 'merge', '--no-commit', '--no-ff', upstream],
                   capture_output=True)
    if not Path(git('rev-parse', '--git-path', 'MERGE_HEAD').decode().strip()).exists():
        sys.exit('The merge did not start')
    conflicts, pending, missing, modules = [], [], set(), []
    table = sorted(json.loads(PERSIAN.read_text(encoding='utf-8')).items(), key=lambda x: -len(x[0]))
    changes = git('diff', '--no-renames', '--name-status', '-z', base, upstream).decode().split('\0')
    with tempfile.TemporaryDirectory() as directory:
        tmp = Path(directory)
        for status, path in zip(changes[::2], changes[1::2]):
            target = renames.get(path, path)
            mode, _, sha = modes.get(path, ('', '', ''))
            if mode in ('160000', '120000'):
                if mode == '160000':
                    git('update-index', '--cacheinfo', f'160000,{sha},{path}')
                    modules.append(path)
                continue
            if status == 'D':
                if target in ours_files:
                    changed = target != path or show(head, target) != show(base, path)
                    remove.append(target)
                    if changed:
                        print(f'removed upstream, had BanDesk edits: {target}')
                continue
            if status != 'A' and target not in ours_files:
                remove.append(path)  # BanDesk removed it.
                continue
            theirs = show(upstream, path)
            if path == CATALOG:
                data, pending = merge_catalog(show(base, path), show(head, target), theirs, rules)
                Path(target).write_bytes(data)
                add.append(target)
                continue
            if path in GENERATED:
                restore.append(target)
                continue
            try:
                new = theirs.decode()
                binary = '\0' in new
            except UnicodeDecodeError:
                binary = True
            if status == 'A' and target not in ours_files:
                if binary or UNSHIPPED.match(path):
                    continue
                lines = new.split('\n')
                text = '\n'.join(rules.brand(x, path) for x in lines)
                target = '/'.join(swap(x) for x in path.split('/')) if path.startswith('apps/desktop/') else path
                if target != path:
                    Path(target).parent.mkdir(parents=True, exist_ok=True)
                    os.replace(path, target)
                    remove.append(path)
                Path(target).write_bytes(text.encode())
                add.append(target)
                continue
            old = b'' if status == 'A' else show(base, path)
            mine = show(head, target)
            if mine == old and (binary or UNSHIPPED.match(path)):
                continue
            if binary:
                restore.append(target)
                print(f'binary changed on both sides, kept BanDesk: {target}')
                continue
            if mine == old:  # Only upstream changed it: brand the new lines.
                seen = set(old.decode('utf-8', 'replace').split('\n'))
                text = '\n'.join(x if x in seen else rules.brand(x, path) for x in new.split('\n'))
                if text != new:
                    Path(target).write_bytes(text.encode())
                    add.append(target)
                continue
            before, after = old.decode('utf-8', 'replace').split('\n'), new.split('\n')
            if path in INLINE:
                before, after = persian(before, table, set()), persian(after, table, missing)
            b, t = adapt(before, mine.decode('utf-8', 'replace').split('\n'), after, path, rules, tmp)
            files = [tmp / x for x in ('ours', 'base', 'theirs')]
            for file, lines in zip(files, (mine.decode().split('\n'), b, t)):
                file.write_bytes('\n'.join(lines).encode())
            keep = ['--ours'] if KEEP_OURS.match(path) else []
            merged = subprocess.run(['git', 'merge-file', '-p', '--diff3', *keep, '-L', 'BanDesk', '-L', 'base',
                                     '-L', 'CrossDesk', *map(str, files)], capture_output=True)
            if merged.returncode > 127:
                sys.exit(f'merge-file failed: {target}')
            if target != path and Path(path).exists():
                remove.append(path)
            Path(target).parent.mkdir(parents=True, exist_ok=True)
            Path(target).write_bytes(merged.stdout)
            if merged.returncode:
                conflicts.append(f'{target} ({merged.returncode})')
            else:
                add.append(target)
    def batch(names, *command):
        if names:
            git(*command, '--pathspec-from-file=-', '--pathspec-file-nul',
                data='\0'.join(names).encode())
    batch(remove, 'rm', '-q', '-f', '--ignore-unmatch')
    batch(restore, 'checkout', '-q', 'HEAD')
    batch(add, 'add')
    pending += sorted(missing)
    if pending:
        print(f'\n{len(pending)} new or changed strings shown in English until translated:')
        print('\n'.join('  ' + x.replace('\n', ' ')[:90] for x in pending))
    generated = subprocess.run([sys.executable, 'localization/generate.py'], capture_output=True, text=True)
    if generated.returncode:
        conflicts.append('localization/generate.py failed: ' + generated.stderr.strip()[-400:])
    unmerged = set(git('diff', '--name-only', '--diff-filter=U').decode().splitlines())
    made = [x for x in git('diff', '--name-only').decode().splitlines()
            if (x not in unmerged or x in GENERATED) and not Path(x).is_dir()]
    batch(made, 'add')
    for entry in git('status', '--porcelain', '-z').decode().split('\0'):
        if entry.startswith('DU '):  # Renamed upstream, removed by BanDesk.
            git('rm', '-q', '-f', '--', entry[3:])
    left = [x for x in git('diff', '--name-only', '--diff-filter=U').decode().splitlines()
            if not any(c.startswith(x) for c in conflicts)]
    conflicts += left
    # BanDesk builds with its own workflow, and actions.lock must match it exactly.
    git('rm', '-rqf', '--ignore-unmatch', '--', '.github/workflows')
    git('checkout', 'HEAD', '--', '.github/workflows')
    if modules:
        # Otherwise a later `git add -A` would put the old revision back.
        git('submodule', 'update', '--init', '--recursive', '--', *modules)
    if conflicts:
        print(f'\n{len(conflicts)} files need a decision:\n  ' + '\n  '.join(conflicts))
        return 3
    print('Merged cleanly')
    return 0


if __name__ == '__main__':
    sys.exit(main())
