"""Prepare an existing, legally obtained game folder. No game downloads."""
from pathlib import Path
import argparse,hashlib,shutil,tarfile
EXPECTED='f5d6fa896a22ca05d31754b46afdfd5361ae5fe02c08803429f1f5d9e9010deb'
WAL={'wal-loader.exe':'43d4b85c332e9ad13ed4a7f7e3bac6df6e333fe17aabc9075e99f6c4242a887c','wal_europar.dll':'6c02ca89057346c452a24ae32719948b569af0381b05464fc0a6a5539bb1fb9a'}
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--wal-archive',type=Path);args=parser.parse_args()
    r=Path(__file__).resolve().parents[1];game=r/'game/Daytona';deps=r/'dependencias';deps.mkdir(exist_ok=True)
    original=next((p for p in [game/'Daytona.exe.original',game/'bkp.exe',game/'Daytona.exe'] if p.is_file() and digest(p)==EXPECTED),None)
    if original is None:raise SystemExit('Place your supported original game in game/ first. See README.')
    active=game/'Daytona.exe'
    if not active.exists() or digest(active)!=EXPECTED:
        backup=game/'Daytona.supplied.exe'
        if active.exists() and not backup.exists():shutil.copy2(active,backup)
        shutil.copy2(original,active)
    if args.wal_archive:
        # Only copy the two necessary executables by basename, never extract paths.
        with tarfile.open(args.wal_archive) as archive:
            for name in ['wal-loader.exe','wal_europar.dll']:
                matches=[m for m in archive.getmembers() if m.isfile() and Path(m.name).name==name]
                if len(matches)!=1:raise ValueError('Ambiguous or absent WAL component: '+name)
                content=archive.extractfile(matches[0]);assert content
                data=content.read()
                if hashlib.sha256(data).hexdigest()!=WAL[name]:raise ValueError('Expected official WAL v0.2 component: '+name)
                (deps/name).write_bytes(data)
    for name in ['wal-loader.exe','wal_europar.dll','daytona_ally.dll']:
        if not (deps/name).is_file():raise SystemExit('Missing dependency: '+name)
        if name in WAL and digest(deps/name)!=WAL[name]:raise SystemExit('Unsupported WAL component: '+name)
    from metric import prepare
    prepare(r)
    (r/'jogar.sh').chmod(0o755)
    print('Game revision verified and prepared. Add jogar.sh to Steam as a native shortcut.')
if __name__=='__main__':main()
