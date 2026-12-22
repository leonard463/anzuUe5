import argparse
import base64
import gzip
import hashlib
import json
import mmap
import os
import re
import struct
import zipfile
from pathlib import Path

import win32crypt
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa

ROOT = Path(__file__).resolve().parents[1]
RELEASE = ROOT / 'Releases'
KEY = Path(os.environ['LOCALAPPDATA']) / 'AnzuPublisher' / 'release.dpapi'
PUBLIC = ROOT / 'Tools/AnzuPublic.txt'
VERSION = re.search(r'^ProjectVersion=(\d+\.\d+\.\d+)\s*$', (ROOT / 'Config/DefaultGame.ini').read_text(encoding='utf-8-sig'), re.M)[1]
GAME = ROOT / 'Playable/Windows'
FIRST_ONLINE = '0.0.4'
FILES = ('AnzuUE5.exe', 'AnzuUpdate.exe', 'AnzuVersion.txt', 'NOTICES.txt', 'VehicleAudio.txt', 'GSI.txt', 'ShinkuReadme.txt')
TREES = ('AnzuUE5/Binaries/', 'AnzuUE5/Content/Paks/', 'AnzuUE5/Plugins/', 'Engine/')
MAX_BLOCK = 262144


def b64(data):
    return base64.b64encode(data).decode('ascii')


def version_number(tag):
    return tuple(map(int, tag.split('.')))


def online_bases():
    for path in sorted((RELEASE / 'Bases').glob('*.json.gz')):
        base = path.name[:-8]
        if version_number(FIRST_ONLINE) <= version_number(base) < version_number(VERSION):
            yield base, path


def signing_key(init=False):
    if init:
        if KEY.exists() or PUBLIC.exists():
            raise RuntimeError('Existing signing key or public key')
        key = rsa.generate_private_key(public_exponent=65537, key_size=3072)
        KEY.parent.mkdir(parents=True, exist_ok=True)
        raw = key.private_bytes(serialization.Encoding.DER, serialization.PrivateFormat.PKCS8, serialization.NoEncryption())
        with KEY.open('xb') as fp:
            fp.write(win32crypt.CryptProtectData(raw, 'Anzu releases', None, None, None, 1))
        PUBLIC.write_text(b64(key.public_key().public_numbers().n.to_bytes(384, 'big')), encoding='ascii')
    key = serialization.load_der_private_key(win32crypt.CryptUnprotectData(KEY.read_bytes(), None, None, None, 1)[1], None)
    if b64(key.public_key().public_numbers().n.to_bytes(384, 'big')) != PUBLIC.read_text().strip():
        raise ValueError('Wrong signing key')
    return key


def included(name):
    return name in FILES or (name.startswith(TREES) and '/Saved/' not in name and name.lower().endswith(
        ('.dll', '.exe', '.pak', '.utoc', '.ucas', '.bin', '.cur', '.ini')))


def chunks(data):
    start = 0
    while start < len(data):
        limit = min(len(data), start + MAX_BLOCK)
        anchor = data.find(b'\x9a\xe3', start + 4096, limit)
        end = limit if anchor < 0 else anchor + 2
        yield start, data[start:end]
        start = end


def digest(file):
    with file.open('rb') as fp:
        return hashlib.file_digest(fp, 'sha256').hexdigest()


def catalogue(folder):
    result = {}
    for file in sorted(folder.rglob('*')):
        name = file.relative_to(folder).as_posix()
        if file.is_file() and included(name):
            blocks = {}
            if file.stat().st_size:
                with file.open('rb') as fp, mmap.mmap(fp.fileno(), 0, access=mmap.ACCESS_READ) as data:
                    for offset, block in chunks(data):
                        blocks[hashlib.sha256(block).hexdigest()] = offset
            result[name] = dict(size=file.stat().st_size, sha=digest(file), blocks=blocks)
    for name in ('AnzuUE5.exe', 'AnzuUE5/Binaries/Win64/AnzuUE5-Win64-Shipping.exe', 'AnzuUE5/Content/Paks/AnzuUE5-Windows.ucas'):
        if name not in result:
            raise ValueError(name)
    return result


def save_base(ver, entries):
    path = RELEASE / 'Bases' / (ver + '.json.gz')
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.exists():
        with gzip.open(path, 'rt') as f:
            if json.load(f) != entries:
                raise RuntimeError('This version already has a different published baseline')
        return
    with gzip.open(path, 'xt') as f:
        json.dump(entries, f, separators=(',', ':'))


def make_patch(folder, base, target, old, new, key, out):
    if version_number(base) >= version_number(target):
        raise ValueError('Expected an upgrade')
    stem = 'Anzu-' + base + '-to-' + target
    delta = out / (stem + '.delta')
    files = []
    with gzip.open(delta, 'wb', compresslevel=3) as stream:
        for name in sorted(old.keys() | new.keys()):
            before, after = old.get(name, {}), new.get(name, {})
            files.append(dict(path=name, old=before.get('sha'), sha=after.get('sha'), size=after.get('size', 0)))
            if not after or before.get('sha') == after['sha'] or not after['size']:
                continue
            index = before.get('blocks', {})
            with (folder / name).open('rb') as fp, mmap.mmap(fp.fileno(), 0, access=mmap.ACCESS_READ) as data:
                for _, block in chunks(data):
                    offset = index.get(hashlib.sha256(block).hexdigest(), -1)
                    stream.write(struct.pack('<qi', offset, len(block)))
                    if offset == -1:
                        stream.write(block)
    length = delta.stat().st_size
    if length >= 2**31:
        raise RuntimeError('Patch exceeds release asset limit')
    manifest = dict(format=1, source=base, target=target, sha=digest(delta), size=length, files=files)
    raw = json.dumps(manifest, separators=(',', ':')).encode('ascii')
    signature = key.sign(raw, padding.PKCS1v15(), hashes.SHA256())
    (out / (stem + '.sig')).write_text(b64(signature) + '\n' + b64(raw), encoding='ascii')
    print(stem, length, manifest['sha'], flush=True)


def release():
    key = signing_key()
    if version_number(VERSION) <= version_number(FIRST_ONLINE):
        raise ValueError('Online patches start with V0.0.5')
    if (RELEASE / 'Bases' / (VERSION + '.json.gz')).exists():
        raise ValueError('Version already published. Increase ProjectVersion before creating a release.')
    if (GAME / 'AnzuVersion.txt').read_text().strip() != VERSION or not (GAME / 'AnzuUpdate.exe').exists():
        raise ValueError('Package first')
    out = RELEASE / ('V' + VERSION)
    out.mkdir(parents=True, exist_ok=True)
    new = catalogue(GAME)
    if not (RELEASE / 'Bases' / (FIRST_ONLINE + '.json.gz')).exists():
        raise ValueError('Missing V0.0.4 baseline')
    for base, path in online_bases():
        with gzip.open(path, 'rt') as f:
            make_patch(GAME, base, VERSION, json.load(f), new, key, out)
    with gzip.open(out / 'candidate.json.gz', 'wt') as f:
        json.dump(new, f, separators=(',', ':'))
    archive = out / ('V' + VERSION + '.zip')
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED, compresslevel=5) as z:
        for name in sorted(new):
            z.write(GAME / name, 'Windows/' + name)
        guide = GAME / '玩法说明书.pdf'
        if guide.exists():
            z.write(guide, 'Windows/' + guide.name)
    if archive.stat().st_size >= 2**31:
        raise RuntimeError('Zip exceeds release asset limit')
    print(archive.name, archive.stat().st_size, digest(archive))
    verify()


def verify():
    out = RELEASE / ('V' + VERSION)
    candidate = out / 'candidate.json.gz'
    index = candidate if candidate.is_file() else RELEASE / 'Bases' / (VERSION + '.json.gz')
    with gzip.open(index, 'rt') as fp:
        files = json.load(fp)
    with zipfile.ZipFile(out / ('V' + VERSION + '.zip')) as z:
        expected = {'Windows/' + name: record['sha'] for name, record in files.items()}
        if (GAME / '玩法说明书.pdf').exists():
            expected['Windows/玩法说明书.pdf'] = digest(GAME / '玩法说明书.pdf')
        if sorted(z.namelist()) != sorted(expected):
            raise ValueError('Unexpected release files')
        for name, sha in expected.items():
            with z.open(name) as stream:
                if hashlib.file_digest(stream, 'sha256').hexdigest() != sha:
                    raise ValueError(name)
    public = rsa.RSAPublicNumbers(65537, int.from_bytes(base64.b64decode(PUBLIC.read_bytes()), 'big')).public_key()
    for base, _ in online_bases():
        stem = 'Anzu-' + base + '-to-' + VERSION
        sig, payload = (out / (stem + '.sig')).read_bytes().splitlines()
        raw = base64.b64decode(payload)
        public.verify(base64.b64decode(sig), raw, padding.PKCS1v15(), hashes.SHA256())
        manifest = json.loads(raw)
        if (manifest['source'] != base or manifest['target'] != VERSION or
                manifest['sha'] != digest(out / (stem + '.delta')) or
                {f['path']: f['sha'] for f in manifest['files'] if f['sha']} != {k: v['sha'] for k, v in files.items()}):
            raise ValueError(stem)
    print('Verified ZIP and signed patches for', VERSION, len(expected), 'files')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('action', choices=['init', 'release', 'verify', 'promote'])
    args = parser.parse_args()
    if args.action == 'init':
        signing_key(True)
    elif args.action == 'verify':
        verify()
    elif args.action == 'promote':
        verify()
        with gzip.open(RELEASE / ('V' + VERSION) / 'candidate.json.gz', 'rt') as f:
            save_base(VERSION, json.load(f))
    else:
        release()
