# R74 · D-Ark Red and Blue

Use the incremental files with a complete R73 checkout. The AMOLED 2.16″ and
LCD 1.54″ builds share the same Digivice code. The aim is a completed ROM
frame every 50 ms. The 4 kHz timer, 200-tick frame period, inputs, audio
levels, save layout, display modes and radio protocol are unchanged.

## What changed

* The CPU checks 34 additional program locations at cartridge open. On a
  match it can evaluate a complete sequence for a keyframe, display list,
  actor transform, effect, sprite, LCD latch or fixed-point calculation.
  The result includes guest registers, scratch words, status, shifts, final
  PC and instruction count. Unsupported conditions, audio callbacks and
  short slices continue through the existing interpreter.
* The boot code registers handlers through one shared function. Each entry
  uses its complete guest word address. A collision can only disable an
  acceleration. No selection depends on a button or scene name.
* With a staging buffer, the D-Ark page reader can send aligned reads
  directly to the filesystem and keep the cursor on sequential pages.
  The buffered reader remains available if setup fails. Both paths check
  for I/O errors before a page is published.
* The next periodic yield is measured from the actual wake time. USB
  summaries include disjoint blocks of 20 ROM intervals, up to the latest
  96 blocks. The device only prints them on pause. No SD writes are needed
  to profile a scene.

## Como medir uma digievolução

1. Conecte a placa e abra `tests\DIGIVICE_USB.cmd` com o novo
   `tests\DARK_USB.cmd` na mesma pasta. Mantenha o terminal em foco.
2. Use o mesmo save, modo Native, zoom e formato nos dois testes. No
   teclado do PC, aperte **D** no começo e **D** no fim da digievolução.
   Repita para as outras. As marcas são locais e não enviam comandos.
3. Segure **C** para abrir o menu do TamaNest logo após o teste. Aguarde o
   TXT. O leitor usa blocos completos dentro das marcas e descarta uma
   margem de 250 ms em cada ponta. Ele estima o alinhamento pelo instante
   de chegada do resumo USB. Uma série curta pode ficar sem bloco válido.
4. Para a medição mais precisa, isole cada cena entre duas pausas.
   Repita 30 segundos no seletor, alternando CARD, DIGIMON e MAP, e faça
   uma gravação só da batalha. Compare a cadência da ROM, a quantidade de
   intervalos acima de 55 ms, o pior intervalo e os contadores de áudio.

## Local regression checks

Use a cartridge file you own. The tests do not bundle or upload one.

```sh
g++ -std=c++20 -O2 -DDV_DIRECT_IO -Wno-subobject-linkage -Icomponents/dmc -Icomponents/dmc/compat tests/digivice_r74.cpp components/dmc/isa/unsp_amalgam.cpp -o /tmp/dvr74
/tmp/dvr74 "$ROM"
python3 -B tests/digivice_r74_usb.py
python3 -B tests/digivice_r72_load.py . "$ROM" 2200 --selector
python3 -B tests/digivice_r72_load.py . "$ROM" 1700
```

The CPU test compares individual instructions and complete state, including
unchanged fallbacks. Run it once per edition. The load test assigns a
synthetic cost to interpreter dispatches. It omits real instruction costs
inside native routines, card latency, panel transfers and task contention.
Use it to compare identical workloads. Only a board log measures actual FPS.
