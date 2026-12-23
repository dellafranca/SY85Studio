"""Build local SY85 Studio 1.0.0 release artifacts from pinned inputs.

Run in the newly extracted final project, not over an installed application.
Requires Windows, Python 3, Visual Studio 2026 C++ tools, Inno Setup and the
previously verified dependency snapshot and original Microsoft runtime.
No downloads, installation, automatic process termination or publication.
"""
import argparse
import hashlib
import pathlib
import re
import shutil
import subprocess
import sys
import uuid
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
NOTICE = 'Docs/Licenses/Dependencies/Embedded-Notices.txt'
PROJECT_MANIFEST = 'Release/FINAL-PROJECT-SHA256.txt'
RUNTIME = '7aca0477c32519e54d888102ecf02495c8c05f83d61858a73bf75958ddc29835'
AUDITS = {
    'JUCE': (3885, '0f3550a4d5ae61c0ca3e2295e7c9a5254b8e36780b5ad7674b46f0c9d86eb3cf'),
    'ASIO': (36, '7fb22170a3627ac47d771c0c2a8c480b4cb6bb021267df91fc024a73dd00b452'),
}
NAME = 'SY85Studio-v1.0.0'
BINARIES = [NAME + '-win-x64-portable.zip', NAME + '-win-x64-setup.exe']


def sha(path):
    digest = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            digest.update(block)
    return digest.hexdigest()


def check(path, expect):
    if not path.is_file() or sha(path) != expect.lower():
        raise ValueError('Missing or different SHA-256: ' + str(path))


def manifest(text):
    files = {}
    folded = set()
    for line in text.splitlines():
        match = re.fullmatch(r'([0-9a-fA-F]{64})  (.+)', line)
        if not match:
            raise ValueError('Invalid hash manifest line')
        digest, rel = match.groups()
        p = pathlib.PurePosixPath(rel)
        if (p.is_absolute() or '..' in p.parts or '.' in p.parts
                or '\\' in rel or ':' in rel or rel.casefold() in folded):
            raise ValueError('Invalid or duplicate manifest path: ' + rel)
        folded.add(rel.casefold())
        files[rel] = digest.lower()
    return files


def read_manifest(path):
    return manifest(path.read_text(encoding='utf-8-sig'))


def checked_tree(root, entries):
    root = root.resolve(strict=True)
    for rel, digest in entries.items():
        p = root.joinpath(*pathlib.PurePosixPath(rel).parts)
        if p.resolve(strict=True) != p:
            raise ValueError('File or ancestor is a link: ' + rel)
        check(p, digest)


def check_zip(zpath, files):
    with zipfile.ZipFile(zpath) as z:
        if len(z.namelist()) != len(files) or set(z.namelist()) != set(files):
            raise ValueError('Unexpected ZIP entry list: ' + zpath.name)
        for rel, digest in files.items():
            with z.open(rel) as stream:
                h = hashlib.sha256()
                for chunk in iter(lambda: stream.read(1024 * 1024), b''):
                    h.update(chunk)
            if h.hexdigest() != digest:
                raise ValueError('ZIP SHA-256 mismatch: ' + rel)


def package_source(out, project, dep_entries, snapshot):
    files = {'SY85Studio/' + rel: (ROOT / rel, digest) for rel, digest in project.items()}
    for rel in (PROJECT_MANIFEST, NOTICE):
        p = ROOT / rel
        files['SY85Studio/' + rel] = (p, sha(p))
    for dep, entries in dep_entries.items():
        for rel, digest in entries.items():
            files['Dependencies/' + dep + '/' + rel] = (snapshot / 'Dependencies' / dep / rel, digest)
    # Keep the distribution self-contained but do not copy the private Audit
    # directory, original runtime, user settings, build tree or binary outputs.
    with zipfile.ZipFile(out, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for name, (path, digest) in sorted(files.items()):
            check(path, digest)
            z.write(path, name)
    check_zip(out, {n: v[1] for n, v in files.items()})
    return len(files)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--snapshot', required=True, type=pathlib.Path)
    p.add_argument('--runtime', required=True, type=pathlib.Path)
    p.add_argument('--iscc', required=True, type=pathlib.Path)
    a = p.parse_args()
    if sys.platform != 'win32':
        raise ValueError('Run release compilation on Windows')
    # Refuse stale project build outputs. This is a final independent build.
    if (ROOT / 'build').exists():
        raise ValueError('Use a fresh extraction; a build directory already exists')
    snapshot = a.snapshot.resolve(strict=True)
    iscc = a.iscc.resolve(strict=True)
    if not iscc.is_file():
        raise ValueError('Inno Setup compiler is missing')
    project = read_manifest(ROOT / PROJECT_MANIFEST)
    checked_tree(ROOT, project)
    dep_entries = {}
    for dep, (count, digest) in AUDITS.items():
        f = snapshot / 'Audit' / (dep + '-SHA256.txt')
        check(f, digest)
        entries = read_manifest(f)
        if len(entries) != count:
            raise ValueError('Unexpected dependency file count: ' + dep)
        checked_tree(snapshot / 'Dependencies' / dep, entries)
        dep_entries[dep] = entries
    # Confirm the collected 36 upstream licence bytes against the exact
    # dependency snapshot, not just against a manifest from the project.
    base = ROOT / 'Docs/Licenses/Dependencies'
    notices = read_manifest(base / 'NOTICE-SHA256.txt')
    if len(notices) != 36:
        raise ValueError('Expected 36 upstream notice files')
    checked_tree(base, notices)
    for rel, digest in notices.items():
        dep, sub = rel.split('/', 1)
        if dep_entries[dep].get(sub) != digest:
            raise ValueError('Notice differs from dependency snapshot: ' + rel)
    print('PASS: project, 3,921 audited dependency files and 36 original notices checked', flush=True)
    check(a.runtime, RUNTIME)
    redist = ROOT / 'Release/prerequisites/vc_redist.x64.exe'
    redist.parent.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(a.runtime, redist)
    check(redist, RUNTIME)
    # Supplemental source comment inventory from exact pinned sources.
    prior = set(snapshot.parent.glob('Embedded-Notice-Evidence-*.txt'))
    subprocess.run([sys.executable, str(ROOT / 'Release/Collect-EmbeddedNotices.py'),
                    '--snapshot', str(snapshot)], check=True)
    reports = set(snapshot.parent.glob('Embedded-Notice-Evidence-*.txt')) - prior
    if len(reports) != 1:
        raise ValueError('Expected one new embedded-notice report')
    report = reports.pop()
    content = report.read_text(encoding='utf-8')
    content = content.replace('PRIVATE - SY85 STUDIO 1.0.0 EMBEDDED NOTICE EVIDENCE',
                              'SY85 STUDIO 1.0.0 SUPPLEMENTAL SOURCE-EMBEDDED NOTICES', 1)
    (ROOT / NOTICE).write_text(content, encoding='utf-8')
    notice_digest = sha(ROOT / NOTICE)
    dist = ROOT / 'dist'
    dist.mkdir(exist_ok=True)
    old = set(dist.glob(NAME + '-win-x64-*'))
    print('Building final restored-branding Release and running tests...', flush=True)
    subprocess.run([
        'powershell.exe', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File',
        str(ROOT / 'Build.ps1'), '-Configuration', 'Release', '-JuceDir',
        str(snapshot / 'Dependencies/JUCE'), '-AsioSdkDir',
        str(snapshot / 'Dependencies/ASIO'), '-RequireInstaller', '-IsccPath', str(iscc)
    ], cwd=ROOT, check=True)
    new = set(dist.glob(NAME + '-win-x64-*')) - old
    if len(new) != 1:
        raise ValueError('Expected one new verified packaging candidate')
    candidate = new.pop()
    sums = read_manifest(candidate / 'SHA256SUMS.txt')
    if set(sums) != set(BINARIES):
        raise ValueError('Unexpected binary candidate manifest')
    checked_tree(candidate, sums)
    portable = candidate / BINARIES[0]
    with zipfile.ZipFile(portable) as z:
        payload = manifest(z.read('PAYLOAD-SHA256.txt').decode('ascii'))
        payload['PAYLOAD-SHA256.txt'] = hashlib.sha256(z.read('PAYLOAD-SHA256.txt')).hexdigest()
    check_zip(portable, payload)
    if payload.get('Prerequisites/vc_redist.x64.exe') != RUNTIME:
        raise ValueError('Portable runtime differs')
    for rel, digest in notices.items():
        if payload.get('Docs/Licenses/Dependencies/' + rel) != digest:
            raise ValueError('Missing or different packaged notice: ' + rel)
    if payload.get(NOTICE) != notice_digest:
        raise ValueError('Missing or different embedded-notice report')
    for rel in ('Docs/SourceAccess.txt','Docs/ThirdPartyNotices.md',
                'Docs/Licenses/Dependencies/NOTICE-SHA256.txt'):
        if payload.get(rel) != sha(ROOT / rel):
            raise ValueError('Missing or different packaged document: ' + rel)
    checked_tree(ROOT, project)
    if sha(ROOT / NOTICE) != notice_digest:
        raise ValueError('Supplemental notices changed during build')
    for dep, entries in dep_entries.items():
        checked_tree(snapshot / 'Dependencies' / dep, entries)
    # Stage under dist but expose only after all verification succeeds.
    token = uuid.uuid4().hex[:8]
    staging = dist / ('.finalizing-' + token)
    staging.mkdir()
    final = dist / (NAME + '-publication-candidate-' + token)
    for n in BINARIES:
        shutil.copyfile(candidate / n, staging / n)
        check(staging / n, sums[n])
    source_name = NAME + '-source.zip'
    entries = package_source(staging / source_name, project, dep_entries, snapshot)
    files = BINARIES + [source_name]
    (staging / 'SHA256SUMS.txt').write_text(
        ''.join(f'{sha(staging / n)}  {n}\n' for n in sorted(files)), encoding='ascii')
    staging.rename(final)
    print('PASS: publication candidate with verified matching source and notices')
    print('SOURCE ZIP FILES:', entries)
    for n in sorted(files):
        print(n, (final / n).stat().st_size, sha(final / n))
    print('FINAL RELEASE DIRECTORY:', final)
    print('Next: install and verify all installed files; test original branding and About. Not uploaded.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError, KeyError, zipfile.BadZipFile) as exc:
        print('FINALIZATION FAILED:', exc, file=sys.stderr)
        sys.exit(1)
