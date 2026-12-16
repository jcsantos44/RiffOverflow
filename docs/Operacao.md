# Operação e recuperação

## Antes de gravar

O pacote funciona no Windows x64. Doctor consulta as saídas Render ativas, mostra o nome do conector e o adaptador. O GUID identifica uma saída do Windows, não o fone no cabo. O Configurator do Equalizer APO é a referência local para verificar a associação do APO. Confira a rota no próprio reprodutor.

O comando plan valida a estrutura do JSON, plugins, nomes de parâmetros, parâmetros de escuta, faixa 0 a 1 e hashes das DLLs. Ele mostra uma cadeia independente da saída. Install sem --apply mostra o bloco com o GUID real e o diretório específico. Os hashes dos dois caminhos diferem intencionalmente. Nem plan nem o aviso de sobreposição interpretam recursivamente Includes ou condicionais do APO.

## O que muda

- Cada perfil gera uma pasta em config/StackOverdrive com hash do endpoint, DLLs, parâmetros e ordem. As DLLs do Atlas e do Ember ficam em bin sob o hash da compilação e são reutilizadas pelas saídas. Os outros plugins ficam na pasta do perfil. Há uma linha de VST por estágio em chain.txt. As linhas desligadas são comentadas. Uma pasta pode ser reaproveitada se o conteúdo for idêntico.
- O harness salva os bytes originais em um .bak local, escreve em arquivo temporário e substitui config.txt. Preserva BOM UTF-8 e bytes preexistentes. Um bloco delimitado por comentários seleciona o GUID, inclui chain.txt e volta a Device all. Ele vem no início do arquivo para não herdar condicionais. O restante continua valendo. Se isso criar processamento duplicado, não aplique.
- Para cada saída, o recibo JSON local guarda o bloco e o backup. Instalar novamente na mesma saída troca o bloco gerenciado. As outras saídas permanecem. Capture o que quiser manter antes da troca. Rollback desvincula, não alterna automaticamente para a versão anterior.
- O Editor pode normalizar espaços, quebras de linha ou comentários. Se modificar o bloco, a ferramenta se recusa a adivinhar onde remover texto. O conteúdo interno de chain.txt pode ser ajustado no painel. Volte ao modo processado e use capture com outro nome. Se o conteúdo da pasta já estiver diferente, use um perfil novo ou reverta só as alterações desejadas no Editor.
- Capture aceita a sintaxe VSTPlugin com Library e pares nome/valor gerados pelo projeto. Não importe configurações de terceiros, blobs ou linhas executáveis. Só as configurações desta cadeia devem entrar na exportação.

## Diagnóstico

| Sintoma | Verificação |
|---|---|
| Não há som diferente | Confirme saída física, Configurator, Include, botão do plugin, Listen, Mix e modo compartilhado do player |
| Editor sobrescreveu a troca | Salve os ajustes manuais, feche o Editor e confira o recibo antes de repetir |
| Benchmark não confirma a DLL | Confira o GUID, taxa, raiz --apo, filtros desligados e mensagens de erro. O verificador procura a mensagem Loaded library no log verboso |
| Gráfico sem dados | A telemetria exige sessão local de console identificável e atividade no APO. A falta do gráfico não prova falha do DSP |
| Duas instâncias do mesmo motor | Use Acompanhar reprodução ou fixe a saída na lateral. Cada instalação atual do Atlas usa um canal próprio. Instâncias antigas podem compartilhar o mesmo medidor |
| Estalos, atraso ou CPU alta | Reduza Quality, evite empilhar processadores FFT e teste uma DLL por vez. Verifique a taxa de amostragem |
| Som áspero ou muito alto | Pause, reduza o volume, cheque distorção em cascata e volte ao original. Não tente vencer desconforto elevando a saída |
| Falta de permissão | Verifique se está na pasta correta, se o Editor fechou e se sua conta pode gravar em config. Não relaxe permissões da instalação |

## Recuperação manual

Com o Editor fechado, faça uma cópia do estado atual. Compare o trecho StackOverdrive BEGIN/END do GUID correto com o bloco no recibo. Remova somente o trecho correspondente se houver certeza da identificação. Se a configuração mudar durante uma troca, confira os .bak e recibos anteriores lado a lado. Uma restauração integral de um .bak também desfaz ajustes alheios posteriores. Nunca apague pastas inteiras do APO. O utilitário não desinstala drivers.
