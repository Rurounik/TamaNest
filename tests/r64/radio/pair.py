#!/usr/bin/env python3
"""Run the actual ROM, adapter and MixAir in two Linux DSOs with a delayed packet pipe."""
import argparse
import ctypes as ct
from pathlib import Path
from collections import deque

def main():
    p=argparse.ArgumentParser()
    p.add_argument("libdir",type=Path)
    p.add_argument('left',nargs=3,metavar='ROM_SAVE_KEYS')
    p.add_argument('right',nargs=3,metavar='ROM_SAVE_KEYS')
    p.add_argument('--delay',type=int,default=2)
    p.add_argument('--drop',type=int,default=0)
    p.add_argument('--ms',type=int,default=30000)
    p.add_argument('--step',type=int,choices=[1,2],default=1)
    p.add_argument('--frames',type=Path)
    p.add_argument('--min-bytes',type=int,default=1)
    p.add_argument('--states',type=Path,help='new directory for test saves')
    p.add_argument('--phone',action='store_true',help='expect App without a peer')
    args=p.parse_args()
    assert args.delay>=1
    if args.states:
        args.states.mkdir(parents=True,exist_ok=False)
    units=[]
    for i,(rom,save,keys) in enumerate((args.left,args.right),1):
        dll=ct.CDLL(str((args.libdir/f'peer{i}.so').resolve()))
        dll.init_peer(rom.encode(),save.encode(),i)
        units.append((dll,[int(k) for k in keys]))
    if args.frames:
        args.frames.mkdir(exist_ok=True,parents=True)
    queue=deque()
    frame=ct.create_string_buffer(32768)
    packet=ct.create_string_buffer(242)
    states=[0,0]
    sent=[0,0]
    seen=total=lost=phones=0
    for ms in range(args.ms):
        while queue and queue[0][0]<=ms:
            _,src,data=queue.popleft()
            units[1-src][0].receive(data,len(data),src+1)
        for i,(dll,keys) in enumerate(units):
            index,t=divmod(ms-2000,800)
            key=keys[index] if 0<=index<len(keys) and t<120 else 0
            status=dll.step_peer(ms,key,frame,args.step)
            if status&1 and args.frames:
                (args.frames/f'{i}_{ms:06}.raw').write_bytes(frame.raw)
            if (states[i]^status)&22:
                print(ms,i,'open',bool(status&2),'link',bool(status&4),'phone',bool(status&16))
            states[i]=status
            if status&16:
                phones|=1<<i
            if states[0]&states[1]&4:
                seen+=1
            n=dll.emit(packet)
            if not n:
                continue
            total+=1
            if args.drop and total%args.drop==0:
                lost+=1
                continue
            data=packet.raw[:n]
            if n>18:
                sent[i]+=n-18
            queue.append((ms+args.delay,i,data))
    print("payload incl. retries",sent,"packets",total,"dropped",lost,"paired",bool(seen))
    ok=bool(seen) and min(sent)>=args.min_bytes and all(dll.closed_peer() for dll,_ in units)
    if args.phone:
        ok=not seen and total==0 and phones==3
    for i,(dll,_) in enumerate(units):
        if args.states:
            assert dll.save_peer(bytes(args.states / f'test-{i}.sav'))
        dll.finish_peer()
    if not ok:
        raise SystemExit(1)

if __name__=="__main__":
    main()
