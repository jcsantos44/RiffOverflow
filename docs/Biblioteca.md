# Biblioteca de dispositivos

Escolha primeiro a conexão e depois o modelo. Cada entrada do [catálogo](../devices/catalog.json) descreve a origem do ajuste e aponta para os mesmos JSONs usados pelo instalador. A escolha de um perfil não muda a saída do Windows.

## Perfis disponíveis

| Dispositivo e conexão | Perfil para copiar | O que entra no APO |
|---|---|---|
| QCY H3 passivo, P2 na MiniFuse 1 | [h3](../profiles/h3.json) | Atlas com o contorno H3 e a caixa aprovada. Ember desligado no Default |
| QCY H3 passivo, P2 na MiniFuse 1 | [h3-ember](../profiles/h3-ember.json) | Atlas com o ajuste de comparação posterior. Ember com saturação par, pronto para ativar |
| HiFiMAN HE400se no FiiO KA11 | [he400se-studio](../profiles/he400se-studio.json) | Atlas com Contour em zero e Ember desligado com Mix em 27%. Painéis completos do Afterglow |
| HiFiMAN HE400se no FiiO KA11 | [he400se](../profiles/he400se.json) | Planar com ataque multibanda e proteção vocal |
| HE400se na MiniFuse 1 | [he400se-u10](../profiles/he400se-u10.json) | TubeColor v2 com a configuração U10 |
| HE400se na MiniFuse 1 | [he400se-tube](../profiles/he400se-tube.json) | HiFiTube v3 com seção de tonalidade ligada |
| HE400se na MiniFuse 1 | [he400se-character](../profiles/he400se-character.json) | HiFiTube v3 com Drive de 14 dB e tonalidade desligada |
| Sistema de caixas via MiniFuse 1 | [room-minifuse](../profiles/room-minifuse.json) | AutoSnap clássico da cadeia das caixas, isolado da correção de sala |

Os perfis de fone vêm dos controles salvos, de comparações de escuta e de testes digitais. Não há curva acústica local dos fones. A identificação da interface indica o caminho usado, não uma calibração do DAC.

- **H3** — No perfil h3-ember, PreA está em −14,8 dB e PreB em −14 dB. O Ember foi salvo com Drive de 42 dB e Odd em zero. A cópia da biblioteca começa com ele desligado. Comece com volume reduzido. Para comparar distorção, mantenha o mesmo Atlas e alterne o A/B no Ember.
- **HE400se** — As três opções valvuladas são alternativas independentes. Foram extraídos somente os parâmetros dos VSTs, inclusive quando divergiam de comentários antigos. Pré-amplificações externas, EQ linear e outras bibliotecas ficaram de fora. O nível final pode diferir da cadeia original.
- **Sennheiser HD 350BT** — Referência em Bluetooth estéreo, Smart Control plano. A comparação existente usava EQ linear. Use `neutral` como ponto de partida até validar um perfil não linear próprio.

Para identificar a cadeia de uma variante execute `python stack.py guide he400se-studio --json`. Confira o campo `afterglow_panels`. A biblioteca cobre combinações de modelo, conexão e finalidade. Uma nova saída pode reutilizar os dois plugins com outros valores. Consulte o [roteiro de extensão](Dispositivos.md) antes de adaptar o DSP.

## Como reutilizar

~~~powershell
python stack.py library
python stack.py library he400se
python stack.py library h3-ember --json
python stack.py new h3-ember meu-h3
python stack.py plan local/meu-h3.json
python stack.py probe local/meu-h3.json
~~~

O catálogo pode ser consultado antes de compilar. Para usar new ou plan, tenha as DLLs e o catálogo de parâmetros do build ou do ZIP. Probe usa NumPy e processa só os estágios ativos. Para testar o Ember em memória, altere o campo enabled dele para true na cópia local. Revise o plano antes de instalar. O caminho guiado é `python stack.py interview meu-perfil`.

## O que foi medido na sala

A MiniFuse 1 alimentou as caixas por Main 1/2. O Andowl BM800 na entrada 1 captou o resultado na posição de escuta. A resposta inclui o sistema de caixas, a sala, a posição e a coloração do microfone. O BM800 não possuía calibração individual. Os valores são relativos e não indicam dB SPL.

| Conjunto | Faixa | Pontos marcados como confiáveis |
|---|---|---|
| [Varredura longa](../devices/room-long.csv) | 31,25 Hz a 17,96 kHz | 105 de 111 |
| [Varredura com ventilador](../devices/room-fan.csv) | 31,25 Hz a 17,96 kHz | 103 de 111 |

A coluna StereoMedian_dB é a mediana estéreo. MedianSNR_dB indica relação sinal-ruído, StereoRange_dB registra a variação entre repetições, e Left_dB e Right_dB são leituras individuais. Reliable preserva a classificação dos arquivos originais. Desconsidere linhas com zero ao comparar resultados.

Na varredura longa, a mediana em 44,19 Hz foi −9,34 dB. A 125 Hz, foi +5,62 dB. Esses números ajudam a contextualizar a escuta naquela posição. Não os transforme automaticamente em reforços ou cortes em outra sala. As tabelas de medição são consultivas. Nenhuma é aplicada como EQ pelo instalador.

## Como cadastrar outro dispositivo

1. Crie uma cópia com `new` ou `interview`. Compare uma mudança por vez. Para capturar o painel de uma instalação gerenciada pelo RiffOverflow, siga [Operação](Operacao.md).
2. Depois de validar, revise o JSON sem informações pessoais e salve em `profiles/<chave>.json`. Use nomes curtos em minúsculas com números, hífen ou sublinhado. Evite nomes usados por outras bases.
3. Adicione a ficha em `devices/catalog.json` com model, origin, notes, profiles e measurements. Cada variante tem route, path e purpose. Use wired, bluetooth ou speakers em path. Mantenha o nome da chave do perfil idêntico ao do arquivo, sem extensão.
4. Guarde curvas próprias em CSV somente se houver medição real e autorização para compartilhar. Use as mesmas colunas dos CSVs de exemplo para varreduras equivalentes. Se o ensaio não for comparável, documente a diferença e adapte o validador, sem inventar canais ou flags. Deixe measurements vazio para ajustes de escuta.
5. Atualize esta tabela e rode `python stack.py test` e `python stack.py pack`. Os testes verificam catálogo, rascunhos do assistente, dados numéricos, parâmetros e renderização. Não publique caminhos locais, GUIDs, gravações ou curvas de terceiros sem permissão.
