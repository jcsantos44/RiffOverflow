# Do fone desconhecido a um perfil reproduzível

## Perguntas antes do primeiro ajuste

Escolha só as que ainda não foram respondidas. Não peça que a pessoa remova ou desative tudo para começar.

1. Qual modelo, revisão e tipo de conexão? O P2 passa por qual saída? Está usando DAC, USB, Bluetooth, caixas, ANC, transparência ou DSP do fabricante?
2. Qual saída realmente toca a música? Há fones e caixas compartilhando o mesmo conector? O aplicativo usa WASAPI exclusivo ou ASIO? Existe outro EQ, compressor, surround ou normalização?
3. O que quer preservar e o que incomoda primeiro? Peça uma música e um instante se disponíveis. Pergunte se o incômodo é no início da nota, numa nota longa ou na cauda.
4. A escuta atual é confortável? Há sensibilidade, distorção ou atraso em jogos? Se houver dor, pare a escuta. Não use varreduras ou teste de limiar para provocar o sintoma.
5. Quer um som limpo, uma coloração discreta ou um experimento extremo? Como gostaria de comparar? Antes de habilitar o Ember, confirme que a pessoa quer distorção no programa inteiro.

## Escolha o motor antes de ajustar

| Situação | Base ou ação | O que preservar |
|---|---|---|
| Aparelho novo, conexão diferente ou histórico incerto | `neutral` com Atlas ativo e Ember preparado | Contour e Open em zero. Monte uma referência com nível confortável |
| QCY H3 passivo via P2 na MiniFuse | `h3` ou `h3-ember` | Contour em 1, proteção e ganhos próprios do H3. Verifique se a saída também alimenta caixas |
| HE400se no KA11 com instrumentos e harmônicos | `he400se-studio` | Contour em 0. Ember disponível, desligado na biblioteca, com mistura de 27% |
| HE400se com o processamento da geração 8.1 | `he400se` com Planar | Motor anterior. O monitor lê a atividade, mas os dois painéis integrados exigem a cadeia Atlas e Ember |
| Saturação isolada | `lab` para Ember sozinho ou entrevista com a opção 8 para manter ambos os painéis | Na entrevista o Atlas fica com Mix em zero e mantém o ganho de saída. Confira o nível ao habilitar Ember |

Cada compilação de Atlas e Ember é compartilhada pelas saídas. O perfil define ordem, ativação e parâmetros. A instalação resolve os binários em `config/StackOverdrive/bin/<hash>/` e cria um `chain.txt` por combinação de saída e configuração. A mesma DLL pode ter duas instâncias com estados independentes. Bus identifica o medidor de cada instância do Atlas. O canal é reservado pelo instalador.

### Reconhecer uma instalação antiga

1. Inspecione os blocos Device e Include ativos, as bibliotecas carregadas e a ordem real dos efeitos. Registre os valores e o estado de ativação antes de editar. Se houver recibo da instalação, capture o perfil salvo. Para DLLs legadas, preserve os arquivos locais e faça a conversão em um rascunho.
2. `AutoSnapH3Studio.dll` foi ajustada para o H3. No Atlas, use Contour em 1 para a ponderação desse modelo. O antigo Room em zero pode ser omitido. Room diferente de zero exige reavaliação, pois o parâmetro mudou de função. Compare especialmente Open em zero, caso em que as versões diferem na ativação dos instrumentos.
3. `AutoSnapHE81.dll` é a geração preservada no Planar. Mudar para Atlas exige uma nova comparação. Comece por `he400se-studio` se a rota coincidir, ou por `neutral`. Confira a soma de Output com PreA e PreB e mantenha os dois modos de escuta em Processado.
4. Compare as duas versões com o mesmo sinal e taxa. Verifique a saída em silêncio, o pico, o RMS, o contraste do ataque, a latência e a preferência do ouvinte. Para alegar equivalência amostra a amostra, compare os vetores alinhados com o mesmo estímulo e parâmetros. Registre o maior erro absoluto e as taxas testadas.
5. Desative a cadeia antiga apenas na saída em migração e mantenha uma cópia recuperável. Verifique se o antigo Include de backup continua comentado. Confira a ordem no arquivo e no log do Benchmark. O comando verify confirma o carregamento das DLLs ativas esperadas, mas não exclui a presença de outras cadeias. Depois confira no Afterglow se o medidor acompanha o perfil correto.

## Caminho para um aparelho novo

Antes de criar outro ajuste, confira a [biblioteca de dispositivos](Biblioteca.md). Se o modelo e a conexão coincidirem, o assistente permite copiar um dos perfis. Na dúvida, comece pela base genérica.

Use `python stack.py new neutral meu-dac-p2`. Se a pessoa preferir perguntas pelo terminal, use `python stack.py interview meu-dac-p2`. Os parâmetros estão em local/meu-dac-p2.json. O nome local identifica a combinação. O GUID entra somente na implantação.

- P2 passivo e USB com DSP podem exigir ajustes diferentes para o mesmo fone. Salve uma variante para cada caminho. Em Bluetooth mantenha ANC, EQ interno e modo de reprodução fixos durante o A/B.
- Com caixas, altere uma variável de cada vez. Um cancelamento geométrico de graves pode permanecer mesmo com mais potência. O harness não faz correção acústica de sala.
- Se o sistema já aplica correção linear, comece com Contour e Open em zero e mantenha folga. A ordem de um EQ e uma distorção altera o resultado.
- Controle primeiro a saída, depois o caráter. A capacidade do amplificador não elimina clipping digital. Os controles PreA e PreB atuam após o detector do Atlas. Para reduzir 1 dB, diminua o valor normalizado correspondente em 0,05.
- O perfil neutral preserva os parâmetros novos em zero, com transientes moderados. Para criar um som novo, prefira os controles independentes. Contour em 1 recupera a ponderação do H3 para o ataque. Nada é inferido automaticamente a partir da marca do fone.

### Exemplo reproduzível, da cópia ao A/B

O exemplo usa um fone desconhecido por cabo. Substitua o nome do rascunho por uma combinação simples de modelo e conexão. Os comandos abaixo trabalham em memória ou em arquivos locais.

~~~powershell
python stack.py doctor
python stack.py library --json
python stack.py guide neutral --json
python stack.py new neutral fone-p2-v1
python stack.py inspect Atlas
python stack.py inspect Ember
python stack.py probe neutral
~~~

Se o primeiro objetivo for definir o baixo, altere apenas `BassDef` na etapa Atlas de `local/fone-p2-v1.json`, de 0 para 0.40. O valor equivale a 1,6 dB na escala do controle. O ganho instantâneo depende do detector. Mantenha Ember desligado durante esta comparação.

~~~powershell
python stack.py guide local/fone-p2-v1.json --json
python stack.py plan local/fone-p2-v1.json
python stack.py probe local/fone-p2-v1.json
~~~

Compare os dois relatórios. Confira `afterglow_panels`, `shared_binary`, `enabled` e `contour_h3_percent` antes de escolher a variante. O comando guide descreve o JSON solicitado com os valores padrão da compilação local. Uma referência de catálogo ausente é normal em um arquivo local. O comando não mede o fone nem lê a instalação ativa. Probe usa um sinal sintético a 44,1 kHz. Para testar a taxa da saída, prossiga com verify após instalar.

Com a saída identificada e os conflitos resolvidos, simule primeiro. Em uma sessão assistida, preencha as variáveis com os dados confirmados pelo usuário ou pela máquina.

~~~powershell
$saida = Read-Host 'GUID da saída confirmado no doctor'
$taxa = Read-Host 'Taxa da saída em Hz'
python stack.py install local/fone-p2-v1.json --device $saida
~~~

Com autorização para aplicar e o Configuration Editor fechado, siga [Operação](Operacao.md). Preserve a cadeia anterior para poder recuperá-la.

~~~powershell
python stack.py install local/fone-p2-v1.json --device $saida --apply
python stack.py verify --device $saida --rate $taxa
python stack.py scope
~~~

No Afterglow, confira o nome da saída que está editando. O monitor em Automático segue a música. A edição fica fixa nesse perfil. **Perfis** oferece entrada numérica. **Atlas** e **Ember** abrem os controles nativos. O gráfico do Atlas lê a cadeia aplicada. O gráfico do Ember simula o rascunho. Use **Aplicar e salvar** para ouvir ou **Aplicar ao soltar** para salvar cada mudança após uma breve pausa. Use **Desfazer aplicação** para restaurar a versão anterior da cadeia.

Ao terminar, selecione Processado nos dois plugins, confirme a ativação do Ember e aplique. Capture com nome novo. Para desvincular uma instalação, o último comando abaixo apenas simula a operação. O rollback remove o bloco gerenciado e não restaura sozinho uma cadeia antiga.

~~~powershell
python stack.py capture fone-p2-aprovado --device $saida
python stack.py guide local/fone-p2-aprovado.json --json
python stack.py rollback --device $saida
~~~

O formato de **Meus presets** pertence ao Afterglow. Para distribuir uma base, use a captura revisada. Remova identificadores pessoais, mantenha Ember desligado nas bases de fábrica e siga [Como cadastrar outro dispositivo](Biblioteca.md#como-cadastrar-outro-dispositivo).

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
| Quer experimentar saturação | Entrevista, opção 8, preset Veludo com saída reduzida | Ganho percebido e distorção de acordes |

Use Studio em 1 e monitoração Listen em 0. Com Studio em 0, a referência legada aplica a caixa da prévia mesmo com os controles de caixa em zero. Para o sinal sem efeito use A/Original. Os detectores são estimativas baseadas em padrões espectrais, sem acesso às pistas isoladas.

## Feche o ciclo

Escolha um trecho curto, repita A e B com a mesma posição e ganho percebido aproximado, depois confira outra música onde não haja o efeito pretendido. Use Delta para buscar vazamento de voz ou sons contínuos. Não eleve o volume para compensar o silêncio do Delta. Pergunte se o resultado continua confortável. Guarde o rascunho aprovado com capture e anote as diferenças em uma cópia local de Sessao.md.

## Quando desenvolver DSP novo

1. Escreva uma hipótese falsificável. Exemplo de limite do motor seria a mesma máscara acentuar pratos e sibilância em todas as regulagens testadas. Guarde um caso positivo e um negativo. Reproduza ambos com sinais de teste sem usar gravações privadas como fixtures públicas.
2. Compare primeiro um perfil candidato com a base. Se os parâmetros atuais resolvem a queixa, cadastre só a variante. Se faltar um comportamento de uso geral, implemente no motor compartilhado com padrão compatível e teste de regressão nos perfis existentes. Reserve uma DLL nova para algoritmos que precisem coexistir ou tenham contrato incompatível.
3. Para um parâmetro novo, confira a ordem e as IDs VST, os presets, o estado inicial e os controles no C++. Preserve o índice de Bus. Revise o validador em `stack.py`, as escalas em `tools/mixer.py`, a compatibilidade dos painéis em `tools/panels.py`, o relatório em `tools/guide.py` e a documentação de [Engenharia](Engenharia.md).
4. Execute build, test e pack. Teste o pacote extraído e verifique duas saídas em configuração temporária. As DLLs da mesma versão devem ser compartilhadas, com Bus distintos no Atlas. Alterar e desfazer o perfil A deve preservar os bytes do B. Registre o que foi testado com sinais sintéticos, no Benchmark e em escuta. Se ainda faltar uma etapa, marque a pendência na [ficha de sessão](Sessao.md).
