# 0.7.1 — Downloads e favoritos

Atualização incremental da 0.7.0 aprovada visualmente pelo usuário no PS3.
Catálogo, capas, fonte e abertura mantidos. A fila usa um único worker:
- X no item que baixa abre o seu progresso, sem duplicar.
- X em outro título prioriza o escolhido e pausa a transferência anterior.
  A troca aguarda a publicação de estado terminal e a junção da thread;
  conferência de hash e preparação para o XMB não são interrompidas.
- Em Downloads, esquerda/direita alternam painel e fila, cima/baixo selecionam
  os itens pausados. X retoma, triângulo pausa, quadrado remove da fila (mantém
  arquivos). Nunca há retomada automática do próximo item ao concluir.
- A fila e a edição são persistidas, com cópia da fila anterior.
- Retomada conserva as regras de Range/ETag e validação de PKG; servidores que
  não permitem retomada segura continuam dando erro explícito. A pausa antes
  do primeiro byte não bloqueia uma nova tentativa.
- Círculo restaura a busca e o cartão anterior. Triângulo favorita/remove
  diretamente no catálogo e na ficha; rodapé mostra o ícone.
- Na ficha instalada, a ação Jogar tem foco visível; direcional navega das
  versões para ela. Seleção padrão privilegia a edição já instalada.
- Títulos comerciais NP usam a abertura nativa pelo XMB, com nome e TITLE_ID
  explícitos; spawn genérico não garante o contexto NPDRM correto. Não se
  altera licença nem se força encerramento do console. Outros aplicativos
  mantêm tentativa de abertura direta e instrução de XMB se retornar erro.
- Nenhum save, jogo instalado, firmware ou configuração do console alterado.

Testes de host: alternância A/B/A, nova solicitação durante a pausa, limite da
fila, item removido, item completo e fila restaurada, além dos testes prévios.
A retomada em servidores reais, instalação, lançamento e navegação física
devem ser homologados no PS3 real.
