"""Build only the project's own 32-bit compatibility DLL."""
from pathlib import Path
import argparse,subprocess,json
def main():
    p=argparse.ArgumentParser();p.add_argument('--cc',default='i686-w64-mingw32-gcc');a=p.parse_args()
    import pefile
    root=Path(__file__).resolve().parents[1];out=root/'dependencias';out.mkdir(exist_ok=True)
    dll=out/'daytona_ally.dll';temporary=out/'daytona_ally-build.dll'
    subprocess.run([a.cc,'-shared','-O2','-Wall',str(root/'source/daytona_ally.c'),str(root/'source/audio_output.c'),'-o',str(temporary),'-lwinmm'],check=True)
    pe=pefile.PE(str(temporary));exports={s.name.decode():s.address for s in pe.DIRECTORY_ENTRY_EXPORT.symbols if s.name};pe.close()
    for category,count in [('pause',4),('audio',4)]:
        selected={k:v for k,v in exports.items() if k.startswith('ally_'+category+'_')}
        if len(selected)!=count:raise RuntimeError('Unexpected DLL exports')
        (root/f'source/{category}-symbols.json').write_text(json.dumps(selected,indent=2)+'\n')
    temporary.replace(dll);print('Built',dll)
if __name__=='__main__':main()
