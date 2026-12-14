# Botão "Auto" do preamp: como funciona (para levar ao MadCatEQ)

## O que faz

Um clique ajusta o preamp (no MadCatEQ, o **Gain**) para o **menor corte que evita clipping**: o pico da curva do EQ fica em 0 dB, sem cortar volume à toa.

- Se nenhuma banda passa de 0 dB (EQ só com cortes), o preamp vai para **0 dB**.
- Se o pico da curva do EQ é, por exemplo, +4,23 dB, o preamp vai para **−4,3 dB** (arredonda o corte **para cima**, em passos de 0,1 dB, para nunca sobrar um resto acima de 0 dB).

## Como calcula (MadCatOTR, `Source/EqCore.cpp`: `peakDb` e `autoPreamp`)

1. Usa só as bandas **ligadas**, com os mesmos coeficientes que o gráfico usa, na taxa de amostragem atual.
2. Varre **2000 frequências em escala log, de 10 Hz até 20 kHz** (ou até 0,4995 × taxa, se for menor) e soma a resposta de todas as bandas em cada ponto.
3. Pega o maior valor: esse é o pico **P** (em dB).
4. Preamp = `P <= 0 ? 0 : -ceil(P * 10) / 10`.

A varredura fina (2000 pontos) acha o pico real mesmo com banda estreita (Q alto) ou com shelves somando, coisa que só olhar o ganho de cada banda não pega: dois PK de +3 dB vizinhos dão mais de +3 dB juntos, e um shelf com Q alto tem um sobressinal acima do ganho nominal.

## Código pronto para o MadCatEQ

O MadCatEQ já tem `coefs(b, fs)` e `magDb(k, f, fs)` (os mesmos do gráfico) e `eqList(cur)` (as bandas que vão para a DAC). Basta:

```js
// pico da curva do EQ (dB), com as bandas que vão para a DAC
function eqPeak(list, fs){
  const ks = list.map(b => coefs({...b, gain: gCl(b)}, fs));   // gCl: o ganho como a DAC vai tocar (limite de ±10 dB)
  if (!ks.length) return 0;
  const f0 = 10, f1 = Math.min(20000, fs * 0.4995), n = 2000;
  let pk = -Infinity;
  for (let i = 0; i < n; i++) {
    const f = f0 * Math.pow(f1 / f0, i / (n - 1));
    let s = 0; for (const k of ks) s += magDb(k, f, fs);
    if (s > pk) pk = s;
  }
  return pk;
}
// Gain automático: o mínimo para o pico ficar em 0 dB, em passos de 0,1 dB
function autoGain(){
  const pk = eqPeak(eqList(cur), VFS());
  let g = pk <= 0 ? 0 : -Math.ceil(pk * 10 - 1e-9) / 10;
  return Math.max(g, -12);   // o Gain da DAC vai de −12 a 0 dB
}
// no botão:  setPre(autoGain())  (e marcar o preset como alterado, como no ajuste manual)
```

## Detalhes da interface no MadCatOTR

- O botão **Auto** fica logo abaixo do campo do preamp.
- No rodapé aparece o aviso **"Sem clipping (pico X dB)"** ou, em destaque, **"Pico +X dB: pode clipar (use Auto)"**. Esse aviso usa o mesmo cálculo e atualiza a cada mudança de banda, então a pessoa vê antes de ouvir.
- Ao gerar o EasyEQ, o preamp já sai com esse valor (os presets dos targets e o Auto EQ manual usam o preamp do squiglink, como no MadCatEQ).

## Diferença no MadCatEQ

O Gain da DAC vai só até **−12 dB**. Se o pico passar de +12 dB, o Auto para em −12 e ainda pode clipar. Nesse caso, vale avisar ("Pico acima de +12 dB: reduza alguma banda").
