# Como trabalhar no Stack Overdrive

Atenda na língua do usuário. Antes de modificar código ou a configuração, identifique se o pedido é para escutar, entender, criar um perfil, investigar uma regressão ou desenvolver DSP. Consulte a documentação específica. Preserve decisões e preferências já dadas.

## Sessão com um novo ouvinte

1. Leia README.md e docs/Dispositivos.md. Execute `python stack.py doctor`. Verifique se há bin/ (ZIP) ou src/ (fontes). Descubra o ambiente virtual e a disponibilidade das ferramentas. Se algo faltar, indique o componente e a finalidade. Não instale drivers nem abra o microfone por conta própria.
2. Descubra modelo, conexão, endpoint, taxa, DSP externo, volume confortável, sintoma, prioridade e referência. Confirme somente o que ainda estiver incerto. Não deduza o fone físico a partir do nome do DAC. Antes de gravar no APO, identifique inequivocamente o GUID de saída e a autorização para aplicar. Não use GUIDs ou SIDs de outra pessoa.
3. Confira se há outra cadeia ativa pelo Editor ou por leitura local dos Includes pertinentes. Cuidado com rotas globais, plugins repetidos, modo exclusivo, amplificação dupla e saídas compartilhadas. Explique o alcance quando o mesmo endpoint alimentar caixas e fones.
4. Crie um rascunho em local/ com new ou interview. Conserve os perfis de fábrica. Consulte `python stack.py library --json` e docs/Biblioteca.md. Confirme modelo, tipo de conexão, DSP e finalidade antes de reutilizar uma variante. Preserve a distinção entre medições acústicas, testes digitais e preferências. Use neutral se não houver correspondência exata. Edite um parâmetro principal por hipótese. Use inspect e docs/Engenharia.md para a escala. Uma alteração de perfil geralmente dispensa recompilar.
5. Use plan e probe na base e na candidata. Registre diferenças, limites, ganho e previsão auditiva. Relate se as observações vêm de sinais sintéticos, do Benchmark, de medições acústicas ou do usuário. Não afirme que um detector isolou um instrumento com certeza. Não confunda dBFS com dB SPL.
6. Para instalar, siga docs/Operacao.md. Sem --apply a operação é simulação. Preserve alterações locais do Editor com capture quando existir recibo. Se houver um conflito, explique-o e mantenha o rascunho. Não sobrescreva blocos alterados manualmente. Não troque a saída padrão do Windows.
7. Valide e ofereça uma comparação curta, com níveis próximos. Pergunte o que mudou no trecho indicado. Aguarde aprovação se a solicitação era uma prévia. Não conclua que o ouvinte gostou com base nas métricas. Se houver dor, interrompa a escuta e prossiga apenas com diagnóstico offline.
8. Guarde o que foi aprovado no JSON local e em uma ficha de sessão. Informe exatamente o que está ativo, como reverter e o que não foi testado. Não publique gravações, configurações, GUIDs, SIDs, histórico de escuta ou relatórios locais.

## Desenvolvimento

- Leia docs/Engenharia.md. Reproduza o sintoma em memória, faça uma mudança pequena, compare com o comportamento anterior. Preserve as IDs e a ordem de parâmetros em versões compatíveis. Não reutilize IDs para plugins diferentes.
- Faça a análise pesada fora da rotina de áudio. Não faça alocações, I/O, criação de janelas ou espera de locks por amostra. Cuide de estados por canal, atraso, mudanças de taxa, automação, bypass e estabilidade em silêncio.
- Antes de entregar, execute build, test e pack na raiz. Para um teste rápido use build Atlas e python -m tools.check Atlas. Use DLLs novas em diretórios versionados. Não substitua bibliotecas carregadas. Verifique os comandos no ZIP extraído em outra pasta quando mudar a distribuição.
- Inclua testes de regressão e atualize a documentação e o assistente para parâmetros novos. Se a pergunta exigir pesquisa, prefira artigos, implementações e documentação técnica primária. Distingua uma ideia inspirada em um artigo de uma implementação fiel.
- Use o Git local para revisão. Não faça push nem crie release pública sem pedido expresso. A lista de arquivos em pack é deliberadamente restrita.
