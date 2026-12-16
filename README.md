# RiffOverflow

**Dez efeitos não lineares para testar, ajustar e usar no Equalizer APO.** O RiffOverflow combina processadores estéreo em C++ com o painel Afterglow e ferramentas de linha de comando para criar perfis por saída, comparar versões sem tocar áudio e desfazer uma instalação.

Quer dar mais ataque ao bumbo sem engrossar o baixo o tempo todo? Comece pelo **Atlas**. Quer ouvir a diferença entre distorção par e ímpar? Abra o **Ember** e compare os modos *Triodo* e *Push-pull*.

[Galeria](#galeria) · [Afterglow](#afterglow) · [Primeiro uso](#primeiro-uso) · [Perfis](#escolha-um-perfil) · [Instalação](#instale-em-uma-saída) · [Desenvolvimento](#desenvolvimento)

![Afterglow com a cadeia dos dez filtros, os controles do Ember e o gráfico de harmônicos](docs/images/Afterglow.png)

*Laboratório do Afterglow com o Ember em solo. O gráfico mostra a saída da DLL para um tom de 1 kHz a −18 dBFS.*

## Galeria

| [Atlas · Ataque por frequência](docs/images/Atlas.png) | [Ember · Distorção harmônica](docs/images/Ember.png) |
| --- | --- |
| [![Atlas com reforços nos graves e agudos e cortes nos médios altos](docs/images/Atlas.png)](docs/images/Atlas.png) | [![Ember com a forma de onda e os harmônicos de H2 a H12](docs/images/Ember.png)](docs/images/Ember.png) |
| O azul mostra o espectro de entrada. Acima da linha de 0 dB, o verde mostra os reforços. Abaixo dela, o laranja marca os cortes. | À esquerda, compare as formas de onda. À direita, veja como o preset Válvula quente distribui a energia entre harmônicos pares em laranja e ímpares em turquesa. |

Clique nas imagens para abrir os painéis em tamanho original. Os gráficos usam sinais sintéticos processados em memória. O Ember usa seu teste interno de 1 kHz a −18 dBFS.

<details>
<summary><strong>Planar</strong> · Compare o mesmo ataque com o Atlas</summary>

O Planar usa o perfil HE400se e o Atlas usa o perfil H3. No mesmo instante do teste a 48 kHz, observe a diferença acima de 10 kHz. Confira também a escala vertical de cada gráfico.

![Planar com o perfil HE400se e cortes nos agudos](docs/images/Planar.png)

</details>

<details>
<summary><strong>AutoSnap, Snap, Impact e Transient</strong> · Controle de ataque e cauda</summary>

**AutoSnap** detecta em quais bandas o som cresce de repente.

![AutoSnap com sensibilidade e piso por banda](docs/images/AutoSnap.png)

**Snap** permite escolher a frequência central e a largura da faixa.

![Snap com o centro ajustado em 83,47 Hz](docs/images/Snap.png)

**Impact** ajusta a duração do ataque e a recuperação do ganho.

![Impact com resposta, corpo e recuperação](docs/images/Impact.png)

**Transient** reúne os três controles básicos de ataque, corte de cauda e mistura.

![Transient com três controles estéreo vinculados](docs/images/Transient.png)

</details>

<details>
<summary><strong>Tube, HiFiTube e TubeColor</strong> · Saturação e timbre</summary>

**Tube** permite ajustar separadamente a contribuição de harmônicos pares e ímpares.

![Tube com controles de polaridade, peso e brilho](docs/images/Tube.png)

**HiFiTube** expõe a realimentação e o tempo de recuperação do estágio de triodo.

![HiFiTube com comparação limpa e medidores de nível](docs/images/HiFiTube.png)

**TubeColor** combina uma família de válvulas com ajustes de drive, polarização e mistura.

![TubeColor com a família 6A2 selecionada](docs/images/TubeColor.png)

</details>

## Primeiro uso

Use Windows x64 e [Python de 64 bits](https://www.python.org/downloads/windows/). A versão de referência é a 3.12. Para aplicar os efeitos à reprodução, instale o [Equalizer APO](https://sourceforge.net/projects/equalizerapo/). Para desenvolver e testar offline, basta o ambiente de desenvolvimento.

| O que você tem | Como começar |
|---|---|
| `RiffOverflow-win-x64.zip` | Extraia em uma pasta própria. As DLLs estão em `bin/`. Pule a compilação. |
| Checkout Git ou `RiffOverflow-source.zip` | Instale [Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/) com desenvolvimento para desktop com C++, MSVC x64 e Windows SDK. Execute `python stack.py build`. |

Abra o PowerShell na pasta que contém `stack.py`. Para descobrir as saídas disponíveis e criar seu primeiro perfil, execute os comandos abaixo.

~~~powershell
python stack.py doctor
python stack.py interview meu-fone
python stack.py plan local/meu-fone.json
~~~

O assistente pergunta sobre a conexão e o primeiro ajuste que você quer testar. O arquivo fica em `local/`, fora do Git. Nenhum desses comandos modifica o APO.

Para usar um assistente de programação, abra o projeto e peça que leia [AGENTS.md](AGENTS.md). O [roteiro para novos dispositivos](docs/Dispositivos.md) inclui um exemplo completo de novo dispositivo, migração das DLLs antigas e critérios para alterar o DSP. Use `python stack.py guide neutral` para conferir a cadeia e `python stack.py guide local/meu-fone.json --json` para analisar um rascunho. O relatório usa o perfil escolhido e os parâmetros do pacote local.

> Identifique minha saída em modo de leitura. Pergunte pelo modelo, pela conexão e pelo trecho que quero melhorar. Crie uma variação local de neutral, compare com a base em memória e mostre o plano antes de instalar. Preserve meus filtros atuais.

## Escolha um perfil

A [biblioteca de dispositivos](docs/Biblioteca.md) reúne oito perfis reutilizáveis, as condições de escuta e duas varreduras acústicas da sala. O catálogo distingue medições de ajustes por preferência. Consulte-o antes de criar uma variante para o mesmo equipamento.

~~~powershell
python stack.py library
python stack.py library h3
python stack.py library he400se --json
python stack.py guide he400se-studio --json
python stack.py new he400se-character meu-he400se
~~~

### Bases para começar

| Perfil | Processamento inicial | Quando usar |
|---|---|---|
| [neutral](profiles/neutral.json) | Atlas com transientes leves, sem contorno H3 nem reforço de instrumentos | Primeiro teste com outro fone ou caixas |
| [h3](profiles/h3.json) | Atlas com contorno, abertura, caixa e instrumentos | QCY H3 via P2 |
| [he400se](profiles/he400se.json) | Planar com proteção de notas sustentadas | HE400se por DAC |
| [he400se-studio](profiles/he400se-studio.json) | Atlas com instrumentos e sem contorno H3. Ember preparado com mistura de 27%, inicialmente desligado | HE400se no KA11 |
| [lab](profiles/lab.json) | Ember desligado | Experimentar saturação sem um modelador de transientes |

**Neutral já altera o som.** Para comparar com o sinal original, use *A/B* no painel do Atlas. Os perfis são pontos de partida de escuta. Um fone por P2, USB e Bluetooth pode exigir três ajustes diferentes.

Para copiar uma base sem passar pela entrevista, use `python stack.py new neutral meu-fone-v2`. Os valores no JSON vão de 0 a 1. Consulte `python stack.py inspect Atlas` e a [tabela de escalas](docs/Engenharia.md) antes de editar.

## Afterglow

Monte a cadeia de cada saída, ajuste os dez efeitos e veja o resultado do rascunho antes de gravar. Com as DLLs [compiladas ou extraídas](#primeiro-uso), prepare o ambiente uma vez e abra o painel.

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
python stack.py scope
~~~

Para explorar sem consultar as saídas instaladas, use `python stack.py scope --demo`. O **Laboratório** também aparece no menu de saída. O monitor anterior em Tk continua disponível com `python stack.py scope --classic`.

### Da cadeia ao som

1. **Escolha a saída** na lateral. **Acompanhar reprodução** segue a telemetria dos perfis compatíveis enquanto o rascunho estiver salvo. Escolher manualmente fixa a saída. Dois fones no mesmo conector analógico exigem seleção manual do perfil.
2. **Monte a cadeia** com **+ Filtro**, as setas e **Remover**. Cada efeito pode aparecer uma vez. Clique em **Ativo** para desligá-lo sem perder seus ajustes. A ordem de cima para baixo é a ordem de processamento.
3. **Ajuste o filtro** arrastando o botão na vertical ou digitando o valor. Segure Shift para ajustes finos. Clique duas vezes para restaurar um valor. Passe o cursor para ler a explicação. **Painel VST** abre os controles nativos e **Usar ajustes** traz os valores para o rascunho.
4. **Compare** usando os gráficos abaixo. **Original** e **Processado** alteram os modos de escuta dos estágios com monitor ou bypass interno. Os demais continuam processando. Para isolar um efeito na análise, escolha **Solo · ligado**.
5. **Salve** a cadeia em **Salvar preset**. **Presets e perfis** recupera os presets da saída, os do laboratório e as bases da biblioteca. Os presets voltam em modo processado e deixam o canal de telemetria a cargo da instalação.
6. **Aplique** em volume baixo, com o Configuration Editor fechado. **Aplicar no APO** grava a saída selecionada. **Recarregar** descarta o rascunho e **Desfazer** restaura a versão anterior. **Aplicar ao soltar** grava as mudanças de parâmetros após uma breve pausa. A recarga do APO pode interromper a reprodução por um instante.

### O que cada gráfico mostra

| Visualização | Fonte e leitura |
|---|---|
| **Ao vivo** | Atlas e Planar com telemetria disponível. As 88 bandas mostram nível em azul, reforço em verde e corte em laranja. Use **Congelar** e mova o cursor pelo histórico. A música continua com a configuração já aplicada. |
| **Onda** | Pulsos sintéticos em 400 ms. Compare o ataque e a cauda na entrada azul e na saída verde com o atraso compensado. |
| **Espectro** | Pico espectral por faixa dos mesmos pulsos, de 20 Hz a 20 kHz. Passe o cursor para ler frequência e nível. |
| **Harmônicos** | Tom de 1 kHz. A forma de onda compara entrada e saída. As barras de H2 a H12 mostram níveis relativos à fundamental, com pares em verde e ímpares em laranja. |

Os três testes rodam nas DLLs locais a 48 kHz, em memória, sem tocar ou gravar áudio. **Solo · ligado** testa o filtro selecionado mesmo quando desligado na cadeia. **Cadeia** respeita a ordem e os estados do rascunho. Pico, variação de RMS e atraso descrevem esse teste. A resposta acústica do fone fica fora dessa análise.

O painel grava apenas cadeias gerenciadas pelo RiffOverflow. Alterações externas e conflitos diretos de saída bloqueiam a gravação. Includes aninhados e condições complexas exigem revisão manual.

## Compare em memória

O teste abaixo usa NumPy em um ambiente isolado. O áudio sintético é processado em memória, sem alto-falantes ou microfone.

~~~powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe stack.py probe neutral
.\.venv\Scripts\python.exe stack.py probe local/meu-fone.json
~~~

Compare o contraste entre o ataque e a cauda, o pico e o ganho por faixa nos relatórios em `local/`. Confira a variação de RMS para distinguir uma mudança de timbre de uma mudança de volume. Esses resultados descrevem o sinal de teste e não medem a resposta acústica do seu fone.

## Instale em uma saída

No Configurator, confirme se o Equalizer APO está associado à saída escolhida. O comando `doctor` lista os dispositivos ativos do Windows. Se fone e caixas compartilham o mesmo DAC, o perfil pode atingir ambos.

**Revise a cadeia existente.** O novo bloco entra antes dos filtros atuais. Se já houver outro Auto Snap, evite duplicá-lo. Salve e feche o Configuration Editor para impedir que a aba antiga sobrescreva a configuração.

Copie o GUID mostrado por `doctor`, incluindo as chaves. Primeiro, simule a instalação.

~~~powershell
$saida = Read-Host 'GUID da saída'
python stack.py install local/meu-fone.json --device $saida
~~~

Confira o plano, pause a reprodução e use `--apply` para gravar. O instalador cria um backup local. Se a instalação estiver em uma pasta personalizada, informe `--apo` com o caminho que contém `Benchmark.exe` e `config/`.

~~~powershell
python stack.py install local/meu-fone.json --device $saida --apply
python stack.py verify --device $saida --rate 48000
~~~

Troque `48000` pela taxa da saída. O verificador executa o Benchmark do APO e procura as DLLs ativas no log. Se todos os efeitos estiverem desligados, como no perfil `lab`, não haverá uma DLL ativa para verificar.

Por compatibilidade, o RiffOverflow preserva o nome interno `StackOverdrive` nas pastas e nos blocos do APO. Abra a cadeia no Afterglow com `python stack.py scope`. Comece em volume baixo. Use *Delta* para conferir o que mudou. O A/B interno mantém os outros plugins da cadeia ativos.

## Guarde ou desfaça os ajustes

Para guardar uma variação portátil, volte a *Processado* nos efeitos com monitor, aplique no Afterglow e escolha um nome novo para a captura.

~~~powershell
python stack.py capture meu-fone-v3 --device $saida
~~~

Para retirar o bloco dessa saída, feche o Editor. O primeiro comando simula e o segundo efetiva a remoção.

~~~powershell
python stack.py rollback --device $saida
python stack.py rollback --device $saida --apply
~~~

O rollback preserva as demais configurações e mantém as pastas de versões antigas. Para restaurar um perfil específico, reinstale seu JSON. Em caso de conflito, consulte o [guia de recuperação](docs/Operacao.md).

## Desenvolvimento

| Família | Plugins |
|---|---|
| Transientes e dinâmica espectral | Atlas, Planar, AutoSnap, Snap, Impact, Transient |
| Saturação e distorção harmônica | Ember, Tube, TubeColor, HiFiTube |

Use uma cópia dos fontes separada da pasta do pacote com `bin/`. Com o ambiente Python acima, execute na raiz do repositório.

~~~powershell
python stack.py build
.\.venv\Scripts\python.exe stack.py test
python stack.py pack
~~~

A suíte testa o processamento, os painéis e a instalação em uma configuração temporária. O pacote em `dist/` inclui código-fonte, scripts de compilação, DLLs, perfis, documentação e licença. Os binários locais não têm assinatura digital. Distribua a partir de uma compilação completa e verificada.

- [Engenharia e contrato dos parâmetros](docs/Engenharia.md)
- [Experimentos de distorção com o Ember](docs/Ember.md)
- [Ficha de comparação de escuta](docs/Sessao.md)
- [Fluxo de testes no Windows](.github/workflows/windows.yml)

## Licença

RiffOverflow é distribuído sob a [GNU General Public License, versão 2](LICENSE), exclusivamente (`GPL-2.0-only`). O projeto é fornecido sem garantia.

## AI Disclaimer

Ferramentas de inteligência artificial foram usadas no desenvolvimento do código, dos testes e da documentação. Os testes automatizados não cobrem todas as combinações de hardware, drivers e níveis de reprodução. Revise as alterações antes de aplicá-las e valide o resultado no seu equipamento.
