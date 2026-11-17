"""Pause this game process and exclude the suspended interval from its clocks."""
from pathlib import Path
import os,signal,struct,time,json
ROOT=Path(__file__).resolve().parents[1]
class Pause:
    def __init__(self):self.stopped={}
    def apply(self,pids,value):
        if value:
            if not pids:raise RuntimeError('Game is not running')
            offsets=json.loads((ROOT/'source/pause-symbols.json').read_text())
            for pid in pids:
                if pid in self.stopped:continue
                rows=Path(f'/proc/{pid}/maps').read_text().splitlines()
                base=next(int(x.split('-')[0],16) for x in rows if 'daytona_ally.dll' in x.lower() and x.split()[2]=='00000000')
                addr={k:base+v for k,v in offsets.items()}
                fd=os.open(f'/proc/{pid}/mem',os.O_RDWR)
                try:
                    assert struct.unpack('<I',os.pread(fd,4,addr['ally_pause_ready']))[0]==3
                    freq=struct.unpack('<Q',os.pread(fd,8,addr['ally_pause_frequency']))[0]
                    assert 1000<=freq<=10**10
                    os.kill(pid,signal.SIGSTOP)
                    for _ in range(100):
                        if '\nState:\tT' in Path(f'/proc/{pid}/status').read_text():break
                        time.sleep(.001)
                    else:raise RuntimeError('Game did not suspend')
                    self.stopped[pid]=(fd,addr,freq,time.monotonic_ns())
                except BaseException:
                    os.kill(pid,signal.SIGCONT);os.close(fd);raise
        else:
            for pid,(fd,addr,freq,started) in list(self.stopped.items()):
                try:
                    elapsed=time.monotonic_ns()-started
                    for name,fmt,delta in [('ally_pause_qpc','<Q',round(elapsed*freq/1e9)),('ally_pause_ms','<I',round(elapsed/1e6))]:
                        size=struct.calcsize(fmt);old=struct.unpack(fmt,os.pread(fd,size,addr[name]))[0]
                        os.pwrite(fd,struct.pack(fmt,(old+delta)&((1<<(8*size))-1)),addr[name])
                    print('Paused time excluded: %.3f seconds'%(elapsed/1e9),flush=True)
                finally:
                    try:os.kill(pid,signal.SIGCONT)
                    except ProcessLookupError:pass
                    os.close(fd);del self.stopped[pid]
