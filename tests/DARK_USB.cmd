@echo off
rem = r"""
setlocal EnableExtensions DisableDelayedExpansion
title TamaNest - Digivice - Diagnostico USB
if defined IDF_PYTHON_ENV_PATH if exist "%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" set "PATH=%IDF_PYTHON_ENV_PATH%\Scripts;%PATH%"
python.exe -I -B -c "import sys;sys.exit(sys.version_info[:2] < (3,10))" >nul 2>&1
if not errorlevel 1 goto :run
py.exe -3 -I -B -c "import sys;sys.exit(sys.version_info[:2] < (3,10))" >nul 2>&1
if errorlevel 1 goto :nopy
py.exe -3 -I -B -u -x "%~f0"
goto :done
:run
python.exe -I -B -u -x "%~f0"
goto :done
:nopy
echo [ERRO] Abra este CMD pelo terminal ESP-IDF usado no FAST_UPDATE.
echo E preciso Python 3.10 ou mais recente. Nada foi feito na placa.
pause
exit /b 1
:done
set "TN_DIAG_EXIT=%errorlevel%"
echo.
pause
exit /b %TN_DIAG_EXIT%
"""
# SPDX-License-Identifier: GPL-3.0-or-later
# Passive USB monitor for the Digivice video counters, Windows + pySerial.
from pathlib import Path
import datetime
import os
import re
import subprocess
import sys
import time

HERE = Path(__file__).resolve()

class Stop(Exception):
    pass

def modules():
    try:
        import serial
        from serial.tools import list_ports
        return int(hasattr(serial,"Serial"))
    except Exception:
        return 0

def interpreters():
    if os.getenv("IDF_PYTHON_ENV_PATH"):
        yield Path(os.environ["IDF_PYTHON_ENV_PATH"])/"Scripts/python.exe"
    for root in (os.getenv("IDF_TOOLS_PATH"), Path.home()/".espressif", Path("C:/Espressif"), Path.home()/"Espressif"):
        if not root:
            continue
        for key in ("idf6.1*","idf6*","idf*","*"):
            yield from sorted((Path(root)/"python_env").glob(key+"/Scripts/python.exe"), reverse=True)

def launch():
    # Also works when opened directly from Downloads instead of an IDF prompt.
    have = modules()
    if sys.argv[1:] == ["--probe"]:
        return {0:70,1:71,2:72}[have]
    if os.name == "nt" and not have and sys.argv[1:] != ["--ready"]:
        seen = {Path(sys.executable).resolve()}
        best = None
        for exe in interpreters():
            if not exe.is_file() or exe.resolve() in seen:
                continue
            seen.add(exe.resolve())
            cmd = [str(exe), "-I","-B","-u","-x",str(HERE)]
            try:
                status = subprocess.run(cmd+["--probe"],timeout=12,stdin=subprocess.DEVNULL,
                         stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode
            except (OSError,subprocess.TimeoutExpired):
                continue
            if status==71:
                best=cmd
                break
        if best:
            return subprocess.call(best+["--ready"])
    if not have:
        raise Stop("Nao achei pySerial. Execute este CMD no terminal ESP-IDF usado no FAST_UPDATE.")
    return main()

def ports():
    from serial.tools import list_ports
    def usb(p):
        desc = " ".join(str(getattr(p,k,"") or "") for k in ("description","hwid","manufacturer")).upper()
        return (re.fullmatch(r"COM\d+",p.device,re.I)
                and not re.search("BTH|BLUETOOTH|RFCOMM",desc)
                and (p.vid is not None or "USB" in desc or "ESP32" in desc or "ESPRESSIF" in desc))
    return {p.device.upper():p for p in list_ports.comports() if usb(p)}

def choose():
    found = ports()
    if not found:
        print("Conecte somente o Waveshare por USB e saia de USB DRIVE. Aguardando 15 s...")
        for _ in range(30):
            time.sleep(.5)
            found=ports()
            if found:
                break
    if not found:
        raise Stop("Nenhuma COM USB. Verifique o cabo de dados e o Gerenciador de Dispositivos.")
    names=sorted(found,key=lambda x:int(x[3:]))
    for name in names:
        p=found[name]
        print("  %s - %s [%04X:%04X]"%(name,str(p.description or "USB")[:65],p.vid or 0,p.pid or 0))
    override=os.getenv("TN_PORT","").strip().upper()
    if override:
        if override not in found:
            raise Stop("TN_PORT ausente na lista de portas USB. Verifique a placa conectada.")
        name=override
    elif len(names)==1 and found[names[0]].vid==0x303a:
        name=names[0]
    else:
        name=input("Digite a COM do Waveshare (ex. COM7, Enter cancela): ").strip().upper()
        if name.isdigit():
            name="COM"+name
        if name not in found:
            raise Stop("Selecao cancelada. Nenhuma porta foi aberta.")
    print("Porta escolhida:",name)
    return found[name]

def same_device(a,b):
    return (a.vid,a.pid)==(b.vid,b.pid) and (
        a.serial_number==b.serial_number if a.serial_number else a.device==b.device)

ANSI=re.compile(r"\x1b\[[0-9;?]*[ -/]*[@-~]")
OPEN=re.compile(r"(R\d{1,3}) open (D-ARK (?:RED|BLUE|COLOR)|D-3 [A-Z0-9]+|DIGIVICE(?: 25TH)?), (LCD154|AMOLED216)")
PAUSE=re.compile(r"ROM \d+\.\d+ fps, panel \d+\.\d+ updates/s \(\d+ extra\), \d+ motion IRQs in \d+s, max gap \d+ms, panel busy \d+, PCM underruns \d+, dropped samples \d+")
METRICS=[
    r"ESP-NOW service \d{1,3} (?:start free \d+ largest \d+|stage (?:network|wifi_init|station|channel|esp_now_init|broadcast|callbacks) result -?\d+|paired [01]|TX \d+ RX \d+ retries \d+ rejected \d+|worker unavailable attempt [1-3])",
    r"blocks age \d+ us count \d+",
    r"blocks \d+ us(?: \d+){6}",
    r"model (?:D-ARK (?:RED|BLUE|COLOR)|D-3 (?:DAISUKE|KEN|PAILDRAMON|COLOR)|DIGIVICE(?: 25TH)?), (?:LCD154|AMOLED216)",
    r"CPU0 compose \d+ frames avg \d+ us peak \d+ us, CPU1 assists \d+, waits \d+ total \d+ us",
    r"CPU0 queue to ready avg \d+ us peak \d+ us",
    r"ROM cadence \d+\.\d{3} fps over \d+ gaps, <=50000us \d+",
    r"ROM gaps us <=55000 \d+ <=75000 \d+ <=100000 \d+ over \d+",
    r"above 55ms: SD only \d+, motion only \d+, both \d+, neither \d+",
    r"spans <=1010ms \d+, >1250ms \d+, longest run >55ms \d+ gaps",
    r"20-frame spans <=1000ms \d+, next 50ms \d+, over \d+, worst \d+ us",
    r"longest gap \d+ us, compose \d+ us, page IO \d+ ms, motion [01]",
    r"SPI strips single \d+ dual \d+, drain errors \d+",
    r"video (?:Native|Smooth) zoom [1-4] shape (?:Round|Square) fx \d+ LCD [01] sat \d+ rows R\d{1,3}",
    r"CPU0 (?:n/a|\d+(?:\.\d+)?%?) CPU1 (?:n/a|\d+(?:\.\d+)?%?) \(estimated, \d+/\d+ task samples\)",
    r"stack free minimum UI \d+, worker \d+",
    r"cache \d+ KiB, total page reads \d+, sprite hits \d+, decodes \d+, voice \d+, music \d+",
    r"DMA staging \d+ KiB, total page IO \d+ ms, slowest \d+ us",
    r"DMA strips \d+ \+ \d+ KiB(?:, scan -?\d+)?",
    r"worker peak \d+ us, \d+ splits, total DAC gaps \(samples\) voice \d+ music \d+",
    r"total DAC samples recovered \d+",
    r"SD ahead \d+ pages peak \d+ us",
    r"waits already due \d+",
    r"internal workspace [01]",
    r"selector \d+ gaps avg \d+ us peak \d+ us late50 \d+ late55 \d+ work \d+ us over50 \d+",
    r"periods \d+ late \d+ recovered ticks \d+ turns \d+ capped \d+",
    r"core work avg \d+ us peak \d+ us over50 \d+ of \d+",
    r"PCM joins \d+, restored silence \d+ samples",
    r"late poses \d+, slow poses \d+(?:, full retries \d+)?",
    r"CPU1 compose avg \d+ us, peak \d+ us over \d+ frames \(includes tile reads\)",
    r"CPU0 panel avg \d+ us, peak \d+ us in \d+ posts",
    r"shake windows \d+, XYZ IRQs \d+, expired \d+",
    r"pending palette on restore, waiting for completed frame",
    r"first panel update", r"restored \.dv\.(?:sav|new|bak)",r"save failed",
    r"ROM \d+\.\d+ fps, panel \d+\.\d+ updates/s"
]
ALLOWED=re.compile(r"(?:R\d{1,3} )?(?:"+"|".join(METRICS)+")")

def filter_line(b):
    line=ANSI.sub("",b.decode("utf-8","replace")).strip()
    slot=re.search(r"\bTamaNest ([a-zA-Z0-9.+_-]{1,32}) \(app slot (ota_[01])\)$",line)
    if slot:
        return "Boot: "+slot[1]+" "+slot[2]
    if "[DIGIVICE]" not in line:
        return None
    v=" ".join(line.split("[DIGIVICE]",1)[1].split())
    if OPEN.fullmatch(v) or PAUSE.fullmatch(v) or ALLOWED.fullmatch(v):
        return v
    return None

def key_stop(markers, save):
    if os.name!="nt":
        return False
    import msvcrt
    if not msvcrt.kbhit():
        return False
    key=msvcrt.getwch()
    if key in ("d","D"):
        markers.append(time.monotonic())
        phase="inicio" if len(markers)%2 else "fim"
        save(f"Digievolucao {(len(markers)+1)//2} {phase} no PC")
    return key in ("\r","\x1b","q","Q")


def evolution_summary(markers, series, save):
    # Align the last complete block with the pause report. Keep only
    # whole windows safely inside the key presses. USB is asynchronous.
    if len(markers)<2:
        return
    if not series:
        save("Sem blocos para cruzar com as marcas.")
        return
    end, count, values=series
    if not 1<=count<=96 or any(not 0<values.get(i,0)<4294967295 for i in range(count)):
        save("Serie incompleta. Sem estimativa por digievolucao.")
        return
    windows=[]
    for i in range(count):
        start=end-values[i]/1e6
        windows.append((start,end,values[i]))
        end=start
    for j,(a,b) in enumerate(zip(markers[::2],markers[1::2]),1):
        full=[dt for start,end,dt in windows if a+.25<=start and end<=b-.25]
        if not full:
            save(f"Digievolucao {j} sem bloco completo entre as marcas")
            continue
        fps=len(full)*20000000/sum(full)
        hits=sum(x<=1000000 for x in full)
        save(f"Digievolucao {j} estimada em {fps:.3f} FPS, {hits}/{len(full)} blocos de 20 intervalos em ate 1 s")


def connect_monitor(p):
    import serial
    limit=time.monotonic()+3
    while time.monotonic()<limit:
        options=[dev for dev in ports().values() if same_device(p,dev)]
        if len(options)==1:
            s=serial.Serial(port=None,baudrate=115200,timeout=.2)
            s.dtr=False
            s.rts=False
            s.port=options[0].device
            try:
                s.open()
                return s
            except (OSError,serial.SerialException):
                s.close()
        time.sleep(.4)
    raise Stop("COM nao abriu. Feche ESPConnect e outros monitores. Se a COM mudou, abra o leitor novamente.")

def monitor(stream,save,seconds=240):
    print("\n[USB] ESCUTANDO. Abra o Digivice do jeito que costuma jogar.")
    print("Jogue ate a cena com defeito. Segure C por 2 segundos para abrir o menu do Nest.")
    print("O TXT fecha apos o resumo do menu. Enter encerra antes. Limite de 4 minutos.")
    print("Opcional na R74, R75, R76, R77 e R78. Aperte D no PC no inicio e no fim de cada digievolucao.")
    print("Abra o menu do Nest logo depois. O resumo usa os ultimos 96 blocos.")
    markers=[]
    series=None
    end=time.monotonic()+seconds
    pending=bytearray()
    finish=0
    count=0
    while time.monotonic()<end and count<160:
        if (finish and time.monotonic()>=finish) or key_stop(markers,save):
            break
        b=stream.read(min(max(stream.in_waiting,1),4096))
        if not b:
            continue
        pending.extend(b.replace(b"\r",b"\n"))
        while b"\n" in pending:
            line,_,pending=pending.partition(b"\n")
            value=filter_line(line)
            if not value:
                continue
            if value.startswith(("R74 blocks age ", "R75 blocks age ", "R76 blocks age ", "R77 blocks age ", "R78 blocks age ")):
                parts=value.split()
                series=(time.monotonic()-int(parts[3])/1e6,int(parts[6]),{})
            elif series and value.startswith(("R74 blocks ", "R75 blocks ", "R76 blocks ", "R77 blocks ", "R78 blocks ")):
                parts=value.split()
                for i,dt in enumerate(parts[4:],int(parts[2])):
                    series[2][i]=int(dt)
            save(value)
            count+=1
            if "SPI strips single" in value or PAUSE.fullmatch(value):
                finish=time.monotonic()+1.3
        if len(pending)>2048:
            pending.clear()
    evolution_summary(markers,series,save)


def main():
    print("\nTamaNest | Digivice | Diagnostico de video via USB")
    print("Feche o ESPConnect e os outros monitores. Conecte apenas o Waveshare que vai medir.")
    print("O leitor nao solicita reset e grava o relatorio somente neste PC.")
    p=choose()
    now=datetime.datetime.now().strftime("%Y%m%d_%H%M%S_%f")
    path=HERE.with_name("DIGIVICE_"+now+".txt")
    with connect_monitor(p) as stream:
        try:
            out=path.open("x",encoding="utf-8")
        except OSError:
            raise Stop("Nao foi possivel criar o TXT. Copie o CMD para uma pasta gravavel.")
        with out:
            rows=[]
            def save(value):
                print(value)
                print(value,file=out,flush=True)
                rows.append(value)
            try:
                monitor(stream,save)
            except (Exception,KeyboardInterrupt) as exc:
                print("Escuta interrompida.",type(exc).__name__)
            if not any(PAUSE.fullmatch(v) for v in rows):
                print("Sem resumo de desempenho. Jogue por alguns segundos e segure C.")
    print("\n[TXT]",path)
    return 0 if rows else 1

if __name__=="__main__":
    try:
        sys.exit(launch())
    except (KeyboardInterrupt,EOFError):
        print("\nCancelado.")
        sys.exit(130)
    except Exception as exc:
        print("\n[ERRO]",str(exc))
        sys.exit(1)
