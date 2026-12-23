"""Local supplement to the 1.0.0 dependency audit; Python 3, standard library only.

Reads only the exact manifest-listed files in the independent source snapshot.
Produces a private, relative-path report. Never uploads, changes or installs
anything. Comment extraction is heuristic: inspect actual source as needed.
"""
import argparse
import collections
import hashlib
import pathlib
import re
import sys
from datetime import datetime


def sha(data):
    return hashlib.sha256(data).hexdigest()


COMMENT = re.compile(
    r'/\*.*?\*/|(?:^[ \t]*//[^\r\n]*(?:\r?\n|$))+'
    r'|(?:^[ \t]*\#[^\r\n]*(?:\r?\n|$))+',
    re.MULTILINE | re.DOTALL,
)
LEGAL = re.compile(
    r'copyright|SPDX-License-Identifier|all rights reserved|'
    r'permission is hereby granted|redistribution and use|'
    r'licen[sc]ed under|licen[sc]e agreement|public domain|'
    r'patent grant|patent license|patent licence|'
    r'GNU (?:General|Affero General) Public License',
    re.IGNORECASE,
)
SOURCE_SUFFIXES = {
    '.h', '.hpp', '.hxx', '.c', '.cpp', '.cc', '.cxx', '.m', '.mm',
    '.inl', '.inc', '.ipp', '.tpp', '.cs', '.java', '.js', '.ts', '.py',
    '.cmake', '.glsl',
}


def verified_files(snapshot, dep):
    base = (snapshot / 'Dependencies' / dep).resolve(strict=True)
    manifest = snapshot / 'Audit' / (dep + '-SHA256.txt')
    seen = set()
    for line in manifest.read_text(encoding='utf-8-sig').splitlines():
        match = re.fullmatch(r'([0-9A-Fa-f]{64})  (.+)', line)
        if not match:
            raise ValueError('Unexpected manifest format: ' + dep)
        digest, rel = match.groups()
        relpath = pathlib.PurePosixPath(rel)
        if (relpath.is_absolute() or '..' in relpath.parts or '\\' in rel
                or ':' in rel or not relpath.parts or rel in seen):
            raise ValueError('Unsafe or duplicate path in ' + dep)
        seen.add(rel)
        path = base.joinpath(*relpath.parts)
        if path.resolve(strict=True) != path or not path.is_file():
            raise ValueError('Nonordinary input: ' + dep + '/' + rel)
        data = path.read_bytes()
        if sha(data) != digest.lower():
            raise ValueError('Source hash mismatch: ' + dep + '/' + rel)
        yield rel, data
    if len(seen) != {'JUCE': 3885, 'ASIO': 36}[dep]:
        raise ValueError('Unexpected source manifest count: ' + dep)


def metadata_file(dep, rel):
    name = pathlib.PurePosixPath(rel).name.lower()
    if name in ('juce_upstream.txt', 'patents', 'patents.txt', 'notice',
                'notice.txt', 'notice.md', 'authors', 'authors.txt',
                'copyright', 'copyright.txt'):
        return True
    if name.startswith('readme') and (
            dep == 'ASIO' or '/jpglib/' in rel.lower()):
        return True
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--snapshot', type=pathlib.Path, required=True)
    args = parser.parse_args()
    snapshot = args.snapshot.resolve(strict=True)
    blocks = collections.defaultdict(set)
    metadata = {}
    omissions = []
    counts = collections.Counter()
    for dep in ('JUCE', 'ASIO'):
        for rel, data in verified_files(snapshot, dep):
            counts[dep] += 1
            name = dep + '/' + rel
            # Only text source / selected provenance documents. Do not copy
            # complete arbitrary SDK source files. Keep non-source notices.
            if metadata_file(dep, rel):
                if b'\x00' not in data and len(data) <= 512 * 1024:
                    metadata[name] = (sha(data), data.decode('utf-8-sig', errors='replace'))
                else:
                    omissions.append(name + ' (metadata nontext or over limit)')
                continue
            p = pathlib.PurePosixPath(rel)
            if p.suffix.lower() not in SOURCE_SUFFIXES and p.name != 'CMakeLists.txt':
                continue
            if len(data) > 8 * 1024 * 1024 or b'\x00' in data:
                omissions.append(name + ' (source nontext or over limit)')
                continue
            source = data.decode('utf-8-sig', errors='replace')
            for match in COMMENT.finditer(source):
                block = match.group()
                if not LEGAL.search(block):
                    continue
                if len(block) > 24000:
                    omissions.append(name + ' (large possible legal comment, inspect locally)')
                    continue
                # Group repeated identical blocks while preserving attribution
                # to every matching relative source path.
                blocks[block].add(name)
    stamp = datetime.now().strftime('%Y%m%d-%H%M%S')
    output = snapshot.parent / ('Embedded-Notice-Evidence-' + stamp + '.txt')
    with output.open('x', encoding='utf-8', newline='\n') as f:
        f.write('PRIVATE - SY85 STUDIO 1.0.0 EMBEDDED NOTICE EVIDENCE\n')
        f.write('Heuristic collection, not a licence or link-map analysis.\n')
        for dep, count in sorted(counts.items()):
            f.write(f'{dep} manifest-listed files checked: {count}\n')
        for name, (digest, content) in sorted(metadata.items()):
            f.write(f'\n=== METADATA {name} SHA256 {digest} ===\n{content}\n')
        for i, (block, paths) in enumerate(sorted(blocks.items(), key=lambda v: (min(v[1]), sha(v[0].encode()))), 1):
            f.write(f'\n=== LEGAL COMMENT {i}: {len(paths)} file(s) ===\n')
            f.write('\n'.join(sorted(paths)) + '\n---\n' + block + '\n')
        f.write('\n=== ITEMS REQUIRING MANUAL INSPECTION ===\n')
        f.write('\n'.join(sorted(set(omissions))) or 'None skipped by size/nontext filter.')
    print('VERIFIED SOURCE FILES:', sum(counts.values()))
    print('DISTINCT POSSIBLE LEGAL COMMENTS:', len(blocks))
    print('PROVENANCE / NOTICE DOCUMENTS:', len(metadata))
    print('MANUAL INSPECTION FLAGS:', len(set(omissions)))
    print('PRIVATE REPORT:', output)
    print('REPORT BYTES:', output.stat().st_size)
    print('REPORT SHA256:', sha(output.read_bytes()))
    print('COLLECTION COMPLETE - NOT PUBLICATION CLEARANCE')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError) as err:
        print('ERROR:', err, file=sys.stderr)
        sys.exit(1)
