from pathlib import Path
import os,json,subprocess,hashlib,configparser,fcntl
from progress import backup
from metric import prepare as prepare_metric
r=Path(__file__).resolve().parents[1]
for name in ['logs','compatdata','saves']:(r/name).mkdir(exist_ok=True)
lock=(r/'logs/session.lock').open('w');fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
game=r/'game/Daytona/Daytona.exe'
if hashlib.sha256(game.read_bytes()).hexdigest()!='f5d6fa896a22ca05d31754b46afdfd5361ae5fe02c08803429f1f5d9e9010deb':raise SystemExit('Unsupported game executable')
from proton_runner import resolve
with (r/'logs/session.log').open('a') as out:
    try:
        runtime, runner = resolve(Path.home()/'.local/share/Steam')
    except FileNotFoundError as exc:
        print(f'Launcher: {exc}', file=out)
        raise SystemExit(str(exc))
    print(f'Launcher: {runner} via {runtime}', file=out)
backup()
prepare_metric(r)
settings={'GameData/config.ini':{'FullHD':{'ENABLE_FULLHD':'1','ENABLE_FULL_SCREEN':'1'},'Network':{'NETWORK_TYPE':'2','FORCE_NET_VALID':'0'},'OpenCV':{'ENABLE_CAPTURE':'0'}},'ShellData/ShellData.ini':{'Credit':{'Freeplay':'1'},'Network':{'CabinetID':'1','NumCabinets':'1'},'Audio':{'MusicVolume':'25','SFXVolume':'30','VoiceVolume':'30'}}}
settings['ShellData/GameSettings.ini']={'GameSettings':{'DIFFICULTY':'VERY EASY'}}
for filename,groups in settings.items():
    path=r/'game'/filename;c=configparser.ConfigParser(interpolation=None,strict=False);c.optionxform=str;c.read(path)
    for group,values in groups.items():
        if not c.has_section(group):c.add_section(group)
        for k,v in values.items():c.set(group,k,v)
    with path.open('w') as f:c.write(f)
env=os.environ.copy();env.update(json.loads((r/'source/runtime-env.json').read_text()))
def win(p):return 'Z:'+str(p).replace('/','\\')
env.update(STEAM_COMPAT_CLIENT_INSTALL_PATH=str(Path.home()/'.local/share/Steam'),STEAM_COMPAT_DATA_PATH=str(r/'compatdata'),WINEDEBUG='-all',WAL_LOG=win(r/'logs/payload.log'),ALLY_CABINET_DLL=win(r/'dependencias/wal_europar.dll'),DXVK_LOG_PATH=str(r/'logs'))
env.pop('LD_PRELOAD',None)
with (r/'logs/controls.log').open('a') as log:
    helper=subprocess.Popen(['python3',str(r/'source/controls.py')],env=env,stdout=log,stderr=subprocess.STDOUT)
    drift=None
    try:
        if (r/'dependencias/rolling.so').is_file() and not (r/'rolling-drift.off').exists():
            with (r/'logs/drift.log').open('w') as trace:
                drift=subprocess.Popen(['python3',str(r/'source/drift.py')],env=env,stdout=trace,stderr=subprocess.STDOUT)
        with (r/'logs/session.log').open('a') as out:
            code=subprocess.call([str(runtime),'--verb=waitforexitandrun','--',str(runner),'waitforexitandrun',str(r/'dependencias/wal-loader.exe'),win(r/'dependencias/daytona_ally.dll'),win(game)],cwd=game.parent,env=env,stdout=out,stderr=subprocess.STDOUT)
    finally:
        if drift is not None:
            drift.terminate()
            try:drift.wait(timeout=2)
            except subprocess.TimeoutExpired:drift.kill();drift.wait()
        helper.terminate()
        try:helper.wait(timeout=8)
        except subprocess.TimeoutExpired:helper.kill();helper.wait()
        backup()
raise SystemExit(code)
