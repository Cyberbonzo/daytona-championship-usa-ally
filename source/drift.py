"""Rolling Start drift bridge for the supported offline Daytona revision."""
import ctypes as C
import fcntl
import hashlib
import math
import os
from pathlib import Path
import struct
import time

ROOT = Path(__file__).resolve().parents[1]
BASE = 0x19b46a0
CODE = 0x1ab46a8
SCALE = 65536 / math.tau
SHA = 'f5d6fa896a22ca05d31754b46afdfd5361ae5fe02c08803429f1f5d9e9010deb'


def wrap(x):
    return (x + 32768) % 65536 - 32768


def load():
    model = C.CDLL(str(ROOT / 'dependencias/rolling.so'))
    d = C.c_double
    model.slide.argtypes = [d]*4 + [C.c_int]*2 + [d]*3 + [C.POINTER(d)]
    model.slide.restype = C.c_int
    model.clear_drift.restype = None
    return model


def find_game():
    for proc in Path('/proc').glob('[0-9]*'):
        try:
            if (proc/'comm').read_text().strip() != 'Daytona.exe':
                continue
            cmd = (proc/'cmdline').read_bytes().replace(b'\\', b'/')
            if ('/' + ROOT.name + '/game/Daytona/Daytona.exe').encode() in cmd:
                return proc
        except OSError:
            pass


def correction(slip, target, front, yaw):
    # Both tyre angles share the same correction. Compensate the chassis
    # heading so that the velocity vector stays continuous. Never touch XYZ.
    delta = round(max(-340, min(340, .49*(target*SCALE-slip))))
    return front+delta, slip+delta, wrap(yaw-delta)


def run(fd, model, sig):
    read = lambda a, n: os.pread(fd, n, a)
    word = lambda a: struct.unpack('<I', read(BASE+a, 4))[0]
    out = C.c_double()
    last = None
    state = count = 0
    delay = 0
    while True:
        time.sleep(.003)
        if word(0x1090) != 0x400000:
            if last is not None:
                model.clear_drift()
                last = None
                state = 0
            time.sleep(.06)
            continue
        ptr = word(0x1220)
        if not 0x503000 <= ptr <= 0x53fd00 or ptr % 16 or read(CODE+0x108b8,64) != sig:
            time.sleep(.1)
            continue
        p = BASE + ptr - 0x500000
        car = read(p, 0x1c8)
        if len(car) != 0x1c8:
            break
        u = lambda off: struct.unpack_from('<I', car, off)[0]
        h = lambda off: struct.unpack_from('<h', car, off)[0]
        if u(8) != 0x300 or u(12) != 0xe150 or word(0x4004c) != ptr:
            model.clear_drift()
            last = None
            time.sleep(.03)
            continue
        pos = car[28:40]
        if last and pos == last[0]:
            continue
        speed, gear = u(24)/3.6, u(0x14c)+1
        road, yaw = h(0x1c6), h(0x58)
        slip, front = h(0x18e), h(0x18c)
        steer = max(-1.,min(1.,h(0xbc)/32512))
        gas, brake = h(0xb8)/255, h(0xb4)/255
        now = time.monotonic()
        prev, last = last, (pos,now,speed,road,ptr)
        if (not prev or now-prev[1]>.2 or ptr != prev[4] or speed < 12 or speed>110
                or not 1<=gear<=4 or abs(speed-prev[2])>4 or abs(slip)>12500
                or abs(front)>24000 or car[0x9d] or car[0xd8] or h(0xd2)
                or word(0x1ab0) or (u(0)&2) or not 0<=brake<=1 or not 0<=gas<=1):
            model.clear_drift()
            delay = now+.23
            state = 0
            continue
        if now<delay:
            continue
        bend = -wrap(road-prev[3])/SCALE*60/speed
        manual = word(0x1464)&1
        status = model.slide(speed,steer,gas,brake,gear,manual,bend,h(0x2c)/SCALE,
                             slip/SCALE,C.byref(out))
        if status:
            vals = correction(slip,out.value,front,yaw)
            if read(p+28,12)==pos and word(0x1220)==ptr and word(0x1090)==0x400000:
                os.pwrite(fd,struct.pack('<hh',*vals[:2]),p+0x18c)
                os.pwrite(fd,struct.pack('<h',vals[2]),p+0x58)
        count += 1
        if status!=state or (status and count%6==0) or (brake>.18 and count%10==0):
            print(f'{now:.3f} mode={status} kmh={speed*3.6:.0f} stick={steer:.2f} LT={brake:.2f} RT={gas:.2f} slip={slip*360/65536:.1f} target={math.degrees(out.value):.1f}',flush=True)
        state = status


def main():
    lock = (ROOT/'logs/drift.lock').open('a')
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    if hashlib.sha256((ROOT/'game/Daytona/Daytona.exe').read_bytes()).hexdigest()!=SHA:
        raise ValueError('Unsupported Daytona revision')
    code=(ROOT/'game/Daytona/rom/daytona_rom/rom_code1.bin').read_bytes()
    if hashlib.sha256(code).hexdigest()!='a5eb9b0d9f078e9e1ed85deedb6b6025d76cc1979af59435d7aec1740de0a8ee':
        raise ValueError('Unsupported Daytona physics revision')
    sig=code[0x108b8:0x108f8]
    model=load()
    while True:
        proc=find_game()
        if proc:
            # Proton can briefly expose the process before the game image is mapped.
            if not any(row.startswith('00400000-') and row.rstrip().endswith('/game/Daytona/Daytona.exe')
                       for row in (proc/'maps').read_text().splitlines()):
                time.sleep(.5)
                continue
            with (proc/'mem').open('r+b',buffering=0) as mem:
                print('Attached to local Daytona',proc.name,flush=True)
                try:
                    run(mem.fileno(),model,sig)
                except (ProcessLookupError,struct.error):
                    pass
                except OSError:
                    if proc.exists():
                        time.sleep(.5)
                        continue
            return
        time.sleep(1)


if __name__ == '__main__':
    main()
