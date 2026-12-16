# Guia do desenvolvedor

## Organização

A raiz contém stack.py. O build localiza vcvars64.bat com vswhere ou usa a variável de ambiente STACK_VARS apontando para esse arquivo. tools/compile.cmd usa MSVC x64, C++17, /MT e API Win32. Os módulos exportam VSTPluginMain pelo ABI VST2, com dois canais float e parâmetros normalizados. Não há dependência do SDK VST durante o build.

| Fonte | Papel |
|---|---|
| Atlas.cpp | Evolução do H3 Studio. STFT, máscaras temporais e espectrais, transientes, coloração, controle de aspereza e caixa com segunda harmônica |
| Planar.cpp | Motor do HE400se 8.1, monitoração de componentes e proteção de notas sustentadas |
| Ember.cpp | Curvas pares e ímpares, 8×, teste interno, nove presets e saídas de diferença |
| HiFiTube.cpp | Variante de simulação com solver e realimentação |
| TubeColor.cpp | Tube Color U10 v2, polarização e cor harmônica |
| Tube.cpp | Tube Harmonics clássico com interpolação e decimação |
| AutoSnap.cpp | Versão anterior do detector automático multibanda |
| Snap.cpp | Modelagem em torno de banda escolhida pelo usuário |
| Impact.cpp | Modelador de envoltória de banda larga |
| Transient.cpp | Room Transient v2, referência simples de ataque e cauda |

As tabelas FIR de oversampling são parte interna da saturação. O estágio linear Room Phase foi excluído. Há uma versão mantida por motor. Builds substituídos do H3 e plugins externos não fazem parte do repositório.

## Contrato dos perfis

Cada JSON tem name e chain, uma lista ordenada com plugin, enabled e params. Use o nome de arquivo sem extensão. Um plugin só pode ocorrer uma vez. Campos omitidos usam os defaults extraídos da DLL. O build grava os nomes VST efetivos em build/parameters.json junto com ID, versão e SHA-256. Use python stack.py inspect Atlas para consultá-los. Evite editar o catálogo manualmente.

No Atlas, para valores lineares, calcule o número normalizado com (valor desejado − mínimo) / (máximo − mínimo). Confira spec[] no fonte. As outras famílias podem ter escalas diferentes. Use sempre a chave VST, não o título traduzido do controle.

| Atlas | Intervalo físico |
|---|---|
| Impact, Snap | 0 a 9 dB |
| Tight | 0 a 15 dB |
| Bass, High | 45 a 300 ms e 12 a 140 ms |
| Floor | −90 a −35 dB na escala do detector |
| Output | −15 a 0 dB |
| PreA, PreB | −15 a +5 dB após detecção |
| SubHit, Cymbal | 0 a 5 dB e 0 a 4 dB |
| Even, Round | 0 a 150%, com a prévia aprovada em 0.6666667 |
| Guitar, BassDef, Rumble, Voice | 0 a 5, 4, 3 e 2,5 dB, respectivamente |
| Quality | 0, 0.5, 1 selecionam uma, duas ou três janelas |
| Listen | Salve em 0. Use o painel para modos de diagnóstico |
| Contour, Open | 0 a 100%. Contour pondera os ataques e Open ajusta o timbre adaptativo |
| Studio | 1 ativa controles novos. 0 usa a referência legada |

**Compatibilidade.** O slot Room do H3 virou Contour no Atlas, que possui ID VST próprio. A conversão da referência original usa Contour 1 e remove Room 0. Planar mantém Room. Os presets neutral, h3 e he400se são separados da identidade Windows. Abertura zero não desliga detectores de instrumentos no Atlas. O botão Legado compara o processamento com os ajustes de base em uso. O A/B interno não desliga efeitos posteriores.

## Testes e extensões

~~~powershell
python stack.py build Atlas
python -m tools.check Atlas
python stack.py test
python stack.py probe h3
python stack.py pack
~~~

- tools/host.py carrega a ABI no processo de teste. Use apenas DLLs confiáveis. A suíte roda testes por módulo em subprocessos e abre as janelas em um pai oculto. Testa silêncio, saída finita, resposta a blocos de 128 e 511 amostras e taxas de 44,1, 48 e 96 kHz. Atlas e Planar verificam a decomposição original + diferença. O teste de Ember inclui 192 kHz, separação por paridade, presets e Mix zero.
- tools/check.py contém o sinal de teste determinístico e simulações de instalação em pasta temporária com duas saídas fictícias. A suíte não modifica o APO do usuário. Probe simula os efeitos ativos em série a 44,1 kHz, descontando o atraso declarado. Mede pico em amplitude linear, RMS, energia em bandas e contraste entre os primeiros 30 ms e a janela de 65 a 130 ms de cada golpe. Os ganhos incluem os pré-amps. Não interprete um único sinal como curva de resposta de um sistema não linear.
- O teste por host offline não cobre todos os ciclos de vida de hosts reais. Verifique manualmente Editor, taxa, configuração e áudio compartilhado depois de instalar. O Benchmark não mede acústica. A latência do Atlas com 2.048 amostras a 44,1 kHz equivale a 46,4 ms, além dos buffers da rota. O Ember adiciona 48 amostras.
- Em src/meters.h, a conta de console é consultada para criar a ACL do medidor na inicialização. Se a conta não estiver disponível, o áudio segue sem medidor. Não amplie o acesso por conveniência. Teste troca de sessão, ausência de áudio e abertura repetida do painel.
- Para acrescentar um motor, use um novo nome ASCII válido para arquivo e parâmetro, ID exclusivo, entrada VSTPluginMain e classe de estado por instância. Registre o nome em PLUGINS, adicione testes específicos e um perfil de exemplo. Atualize a lista de distribuição se o novo motor precisar de dados auxiliares. Os atalhos são descobertos em profiles/. Registre cada nova variante em devices/catalog.json conforme o [guia da biblioteca](Biblioteca.md).
- O ZIP é gerado a partir de uma lista restrita. Verifique que os artefatos correspondem ao código atual com um build completo antes de empacotar. O SHA-256 do catálogo detecta mudanças nos arquivos e não autentica o fornecedor. A automação em .github/workflows/windows.yml reproduz as etapas em Windows, sem acesso ao áudio do usuário.

## Leituras para pesquisa

- [SuperFlux e supressão de vibrato](https://www.cp.jku.at/research/papers/Boeck_Widmer_DAFx_2013.pdf)
- [Separação harmônica e percussiva por medianas](https://dafx.de/paper-archive/2010/DAFx10/DerryFitzGerald_DAFx10_P15.pdf)
- [DAFX, processamento não linear](https://dafx.de/DAFX_Book_Page/chapter5.html)
- [Oversampling para waveshaping](https://aes.org/publications/elibrary/elibrary-page/?id=20485)
- [Polinômios de Chebyshev](https://csound.com/docs/manual/chebyshevpoly.html)

Essas referências orientam experimentos. O projeto combina implementações próprias e aproximações.

## Atlas compartilhado

O Atlas 1002 acrescenta Bus ao fim da lista de parâmetros VST. O valor normalizado seleciona um dos 256 registros do mapeamento de medidores. Zero fica reservado para o uso avulso. O instalador atribui os canais 1 a 255 às cadeias. O painel nativo, a captura de perfis e os presets do Afterglow preservam a atribuição local. Não inclua Bus nos JSONs portáveis.

Cada instância tem seu próprio estado DSP. O canal só afeta a telemetria. O Ember não usa esse mapeamento. Os testes de instalação verificam o compartilhamento das DLLs, o isolamento dos canais, o bloqueio de rascunhos obsoletos e a restauração byte a byte.

## Painéis nativos no Afterglow

A interface Qt de `tools/suite.py` usa o catálogo de parâmetros em `tools/parameters.py` e os componentes de `tools/widgets.py`. O diálogo nativo cria uma instância local da DLL do pacote, recolhe os valores ao aceitar e mantém Bus sob controle da instalação. A cadeia em `tools/rack.py` confere a rota, rejeita comandos desconhecidos e grava um backup antes da substituição atômica.

O analisador em `tools/analyzer.py` processa cópias do rascunho numa fila de trabalho. Resultados obsoletos são descartados. O host compensa o atraso informado por cada DLL. O gráfico harmônico usa os últimos 200 ms de um tom de 400 ms com janela de Hann. O monitor em `tools/meters.py` lê a telemetria do APO separadamente.

Ao cadastrar um filtro, adicione o título e a família em `tools/rack.py`, as escalas, dicas e opções em `tools/parameters.py` e valide o mapeamento com `tests/studio_ui.py`. O teste abre as dez interfaces, processa os sinais e exercita edição, presets, conflitos e restauração em saídas temporárias.

No monitor clássico em tools/panels.py, cada painel recebe uma instância local do plugin do pacote, validada pelo hash em parameters.json. O host usa o tamanho declarado no opcode 13, abre a janela filha com 14 e fecha com 15 antes de liberar a instância. O áudio continua no APO. O painel do Atlas usa o Bus do perfil para ler o medidor correspondente. A interface lê alterações de parâmetros a cada 75 ms e preserva Bus, inclusive após escolher um preset de fábrica.

O teste tests/panels.py abre as duas interfaces em uma janela oculta. Ele exercita aplicação automática, troca de efeito, troca de saída, edição numérica e recuperação de presets em uma instalação temporária. Feche a instância do Afterglow antes de recompilar as DLLs que ela carregou.
