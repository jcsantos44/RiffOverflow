# Ember Harmonic Lab

VST2 x64 estéreo para Equalizer APO. Em StackOverdrive, ligue o bloco Ember depois do Auto Snap e abra o painel. Antes de comparar presets, reduza o volume da interface. O nível de saída varia com o material e a saturação.

## Experimentos

- Comece em Default. A/B alterna entre original e processado, alinhados no tempo. Delta toca a diferença antes do limitador.
- Compare Triodo e Push-pull. Só pares e Só ímpares isolam os dois ramos da distorção. O ramo ímpar também contém a parte da fundamental que a curva comprime.
- Em Zero, suba H2 e H3 individualmente. Varie Drive e veja o espectro. H4 a H7 também alteram ordens inferiores. Inverter Polaridade muda o sinal do ramo par. O centro desse controle desliga os pares.
- Graves limpos preserva a entrada original e remove graves do caminho de saturação. Sag faz o drive recuar temporariamente nos sons mais fortes. Compensação recupera parte do ganho e Saída ajusta o nível final, inclusive no A/B.
- Use Veludo para voz, Ferro para baixo, Brasa para guitarra. Overdrive e Reator exploram distorção extrema. Os nomes sugerem uma cor. O plugin processa todo o sinal estéreo.
- Ao abrir recupera os parâmetros que estavam ativos na abertura do painel. Default recupera o timbre inicial e conserva a Saída.

## Como ler o gráfico

A cada ajuste, outra instância processa em memória uma senoide de 1 kHz com pico em −18 dBFS a 48 kHz no modo Processado. O gráfico mostra dois ciclos de referência sobrepostos, um original e um processado, com amplitudes normalizadas. As barras indicam dB relativos à fundamental. A porcentagem usa a raiz da soma das potências H2 a H12 dividida pela amplitude da fundamental. Não é um analisador em tempo real da música.

H2 a H7 são controles de curvas. A resposta depende de nível, frequência e ajustes combinados. Acordes e misturas produzem intermodulação. A síntese usa saturação suave e termos polinomiais derivados de Chebyshev. Não há simulação de circuito.

## Implementação

Oversampling 8× com FIR de interpolação e decimação, atraso total de 48 amostras, bloqueio DC no ramo de efeito e teto de pico de amostra em 0,94, compartilhado entre canais. A proteção não mede picos entre amostras nem pressão acústica.
