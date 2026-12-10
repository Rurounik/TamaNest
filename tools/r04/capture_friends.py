"""Read-only serial monitor. Reconnect after a USB reset; never toggles DTR/RTS."""
import sys,time,datetime
from pathlib import Path
import serial
from serial.tools import list_ports
log=Path(sys.argv[1]); first=None
with log.open('ab',buffering=0) as out:
    def emit(msg):
        data=('\n--- '+datetime.datetime.now().isoformat(timespec='seconds')+' '+msg+' ---\n').encode()
        out.write(data);sys.stdout.buffer.write(data);sys.stdout.buffer.flush()
    try:
        while True:
            ports=list(list_ports.comports()); native=[p for p in ports if p.vid==0x303a]
            fallback=[p for p in ports if p.vid in (0x10c4,0x1a86,0x0403,0x067b) and p.device.upper()=='COM5']
            candidates=native or fallback
            if first is not None:
                vid,pid,serialnum=first
                candidates=[p for p in candidates if p.vid==vid and p.pid==pid and (not serialnum or p.serial_number==serialnum)]
            if len(candidates)!=1:
                time.sleep(1);continue
            p=candidates[0];first=(p.vid,p.pid,p.serial_number)
            s=serial.Serial(port=None,baudrate=115200,timeout=.2);s.dtr=False;s.rts=False;s.port=p.device
            try:
                s.open();emit('Monitor conectado '+p.device)
                while True:
                    b=s.read(max(1,s.in_waiting))
                    if b:out.write(b);sys.stdout.buffer.write(b);sys.stdout.buffer.flush()
            except (serial.SerialException,OSError) as e:
                emit('USB desconectado/indisponivel; aguardando reconexao: '+str(e));time.sleep(1)
            finally:
                s.close()
    except KeyboardInterrupt:
        emit('Captura encerrada')
