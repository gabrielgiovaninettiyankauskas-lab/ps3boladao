# PS3 Boladão 0.7.3

Atualização incremental da 0.7.2 (30a068115d3c6e8857708c068dd54b9397bf6b22).
O pacote mantém BOLD00001 e usa APP_VER 04.33. Guarde a versão anterior. Aguarde o fim de qualquer gravação, pause as transferências e saia pelo botão PS. No Gerenciador de Pacotes, instale o PKG do Boladão sobre a 0.7.2. Não é preciso desinstalar o app, o PKGi ou qualquer jogo. Para a primeira conferência, abra a biblioteca e verifique a fila e os favoritos.

## Controle

- L1 e R1 percorrem as sete seções do topo. A borda clara indica o item em foco.
- Na vitrine, Cima seleciona a pesquisa e X abre o teclado. Quadrado abre a busca diretamente. R2 seleciona a primeira sugestão. Use Cima e Baixo para escolher, X para ver a ficha e Círculo para voltar. START confirma o texto.
- X ou START ativa a ação indicada no título. R3 abre a ficha e permite revisar a edição antes de iniciar. Triângulo marca ou remove o favorito. Se a gravação falhar, a tela volta ao estado anterior.
- Em Downloads, Triângulo solicita a pausa da transferência em foco. Espere aparecer Pausado. Direita entra na fila, Cima e Baixo selecionam e X ou START retoma o item. Esquerda volta ao painel ativo. Quadrado remove da fila e preserva o parcial. Ao trocar de jogo, o próximo aguarda a parada do anterior.
- Círculo volta. Na tela inicial, pede confirmação para sair. START sozinho não confirma exclusão nem saída nessa confirmação.

## Progresso e instalação

O painel usa os bytes da operação e o total informado pelo servidor ou pela ficha. Sem total, exibe os bytes recebidos. Sem taxa ou total não há previsão de tempo. O tempo restante é estimado e varia com a rede. Uma pausa pode levar até o fim da leitura HTTP atual. A retomada pode conferir o trecho salvo antes de continuar.

100% do download e PKG conferido ainda exigem preparar a instalação. Pressione X para preparar, siga a instrução e use PS > Sair do jogo. No XMB, acesse Jogo > Gerenciador de Pacotes > Instalar arquivos PKG > Armazenamento interno. Escolha o arquivo indicado. A instalação é confirmada no sistema. O app não controla o progresso dessa etapa.

Para títulos digitais que usam o XMB, JOGAR mostra o título e a orientação de abertura pelo sistema. Em Meus jogos, Quadrado atualiza a lista. A identificação da instalação não valida licença nem garante compatibilidade. Nenhum atalho novo de execução foi introduzido.

## Validação

- No computador, 43 cenas de teste com dados locais e chamadas de sistema substituídas apenas no ensaio. Conferência das caixas de texto, limites da tela, busca, controle, troca A/B/A, fila e diálogos com sanitizadores de endereço e comportamento indefinido. A arte de abertura é verificada separadamente no empacotamento.
- O fluxo previa-073 executa os testes C e do site antes do PS3DK. O empacotamento extrai e confere o identificador, as versões, o executável, o ícone, a arte inicial, o SHA-256 e a integridade do ZIP.
- O código de transferência, a leitura PKGi e a política de execução da versão anterior foram preservados. A interface continua em C e tiny3d. A reserva das texturas de capa passa de dez a cinco áreas de 256 × 144 × 4 bytes. As imagens são solicitadas para itens visíveis, com prioridade para a transferência do jogo.

## Pendente no PS3 físico

1. Verificar primeira abertura, imagem, nitidez, margens da TV, resposta do controle e fluidez em 720p e 1080p.
2. Navegar em várias páginas, buscar com e sem cache, conferir edição instalada e favoritos após reabrir.
3. Com conteúdo autorizado, alternar A, B e A, pausar, reabrir e retomar com rede real, incluindo servidores sem ETag. Verificar o tamanho final.
4. Preparar um pacote de teste, confirmar no XMB e verificar a detecção após a instalação. Conferir X e START no mesmo título pela vitrine, por Favoritos e por Meus jogos.
5. Conferir a preservação dos jogos e saves existentes. Não testar por reinstalação sobre esses jogos.
