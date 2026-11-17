"""Select the existing English km/h sprite from the user's own game assets."""
from pathlib import Path
import hashlib,struct
ORIGINAL='c4b5a6d057ba500ded414febf6d393d5917aa7bd6d94b24461937d63c3e9b104'
def prepare(root):
    path=Path(root)/'game/Daytona/rom/sprite/usa_game.farc'
    original=Path(root)/'saves/original-assets/usa_game.farc'
    current=path.read_bytes()
    if not original.exists():
        if hashlib.sha256(current).hexdigest()!=ORIGINAL:raise ValueError('Unsupported English sprite archive')
        original.parent.mkdir(parents=True,exist_ok=True);original.write_bytes(current)
    raw=original.read_bytes()
    if hashlib.sha256(raw).hexdigest()!=ORIGINAL:raise ValueError('Invalid sprite backup')
    assert raw[:4]==b'FArc' and raw[12:23]==b'sprite.bin\0'
    start,size=struct.unpack_from('>II',raw,23)
    count,table=struct.unpack_from('<II',raw,start+4)
    assert count==69 and table==64
    # The existing sprite records 6 and 7 are the English km/h and MPH labels.
    kmh=struct.unpack_from('<I',raw,start+table+6*4)[0]
    mph=struct.unpack_from('<I',raw,start+table+7*4)[0]
    assert kmh==0x500 and mph==0x200 and max(kmh,mph)+64<=size
    out=bytearray(raw)
    struct.pack_into('<I',out,start+table+7*4,kmh)
    if current!=out:
        tmp=path.with_suffix('.metric-tmp');tmp.write_bytes(out);tmp.replace(path)
    return hashlib.sha256(out).hexdigest()
if __name__=='__main__':print(prepare(Path(__file__).resolve().parents[1]))
