"""Back up native score files; never invent unsupported career progression."""
from pathlib import Path
import hashlib,json,time,zipfile,os,io
ROOT=Path(__file__).resolve().parents[1]
last=None
def backup():
    global last
    files={}
    for folder in ['ShellData','GameData']:
        base=ROOT/'game'/folder
        for p in base.rglob('*'):
            if p.is_file() and p.suffix.lower() in ('.ini','.xml') and p.stat().st_size<2000000:
                files[p.relative_to(ROOT/'game').as_posix()]=p.read_bytes()
    digest=hashlib.sha256(b''.join(n.encode()+v for n,v in sorted(files.items()))).hexdigest()
    if not files or last==digest:return
    out=io.BytesIO()
    with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
        for n,v in files.items():z.writestr(n,v)
    target=ROOT/'saves';target.mkdir(exist_ok=True)
    tmp=target/'snapshot.tmp'
    with tmp.open('wb') as f:f.write(out.getvalue());f.flush();os.fsync(f.fileno())
    os.replace(tmp,target/(str(time.time_ns())+'.zip'));last=digest
    for old in sorted(target.glob('*.zip'))[:-10]:old.unlink()
