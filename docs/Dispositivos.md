# Do fone desconhecido a um perfil reproduzível

## Perguntas antes do primeiro ajuste

Escolha só as que ainda não foram respondidas. Não peça que a pessoa remova ou desative tudo para começar.

1. Qual modelo, revisão e tipo de conexão? O P2 passa por qual saída? Está usando DAC, USB, Bluetooth, caixas, ANC, transparência ou DSP do fabricante?
2. Qual saída realmente toca a música? Há fones e caixas compartilhando o mesmo conector? O aplicativo usa WASAPI exclusivo ou ASIO? Existe outro EQ, compressor, surround ou normalização?
3. O que quer preservar e o que incomoda primeiro? Peça uma música e um instante se disponíveis. Pergunte se o incômodo é no início da nota, numa nota longa ou na cauda.
4. A escuta atual é confortável? Há sensibilidade, distorção ou atraso em jogos? Se houver dor, pare a escuta. Não use varreduras ou teste de limiar para provocar o sintoma.
5. Quer um som limpo, uma coloração discreta ou um experimento extremo? Como gostaria de comparar? Antes de habilitar o Ember, confirme que a pessoa quer distorção no programa inteiro.

## Caminho para um aparelho novo

Antes de criar outro ajuste, confira a [biblioteca de dispositivos](Biblioteca.md). Se o modelo e a conexão coincidirem, o assistente permite copiar um dos perfis. Na dúvida, comece pela base genérica.

Use `python stack.py new neutral meu-dac-p2`. Se a pessoa preferir perguntas pelo terminal, use `python stack.py interview meu-dac-p2`. Os parâmetros estão em local/meu-dac-p2.json. O nome local identifica a combinação. O GUID entra somente na implantação.

- P2 passivo e USB com DSP podem exigir ajustes diferentes para o mesmo fone. Salve uma variante para cada caminho. Em Bluetooth mantenha ANC, EQ interno e modo de reprodução fixos durante o A/B.
- Com caixas, altere uma variável de cada vez. Um cancelamento geométrico de graves pode permanecer mesmo com mais potência. O harness não faz correção acústica de sala.
- Se o sistema já aplica correção linear, comece com Contour e Open em zero e mantenha folga. A ordem de um EQ e uma distorção altera o resultado.
- Controle primeiro a saída, depois o caráter. A capacidade do amplificador não elimina clipping digital. Os controles PreA e PreB atuam após o detector do Atlas. Para reduzir 1 dB, diminua o valor normalizado correspondente em 0,05.
- O perfil neutral preserva os parâmetros novos em zero, com transientes moderados. Para criar um som novo, prefira os controles independentes. Contour em 1 recupera a ponderação do H3 para o ataque. Nada é inferido automaticamente a partir da marca do fone.

## Hipóteses para o primeiro teste

Os números são valores JSON absolutos para testar sobre neutral. Faça uma variação por vez, compare e recue se o efeito colateral superar a melhora.

| Relato | Primeira mudança | Preste atenção |
|---|---|---|
| Bumbo fraco no início | Impact 0.45 | Ataques de baixo e compressão de pico |
| Falta profundidade depois do golpe | Rumble 0.25 | Cauda excessiva ou excursão no grave |
| Baixo desaparece entre os bumbos | BassDef 0.40 | Graves médios cobrindo a voz |
| Precisa encurtar a cauda | Tight 0.35 | Sílabas cortadas ou efeito de bombeamento |
| Caixa seca e dolorosa | Apenas depois de cessar o desconforto, Round 0.35 | Perda de presença |
| Caixa sem corpo | Even 0.30 | Intermodulação e falsos disparos |
| Solo agudo ardido | Guitar 0.45 | Vogais recuadas ou guitarra opaca |
| Voz distante | Voice 0.35 | Outros instrumentos centralizados |
| Pratos apagados | Cymbal 0.25 | Sibilância e ruído persistente |
| Quer experimentar saturação | Perfil lab, preset Veludo com saída reduzida | Ganho percebido e distorção de acordes |

Use Studio em 1 e monitoração Listen em 0. Com Studio em 0, a referência legada aplica a caixa da prévia mesmo com os controles de caixa em zero. Para o sinal sem efeito use A/Original. Os detectores são estimativas baseadas em padrões espectrais, sem acesso às pistas isoladas.

## Feche o ciclo

Escolha um trecho curto, repita A e B com a mesma posição e ganho percebido aproximado, depois confira outra música onde não haja o efeito pretendido. Use Delta para buscar vazamento de voz ou sons contínuos. Não eleve o volume para compensar o silêncio do Delta. Pergunte se o resultado continua confortável. Guarde o rascunho aprovado com capture e anote as diferenças em uma cópia local de Sessao.md.
