# PS3 Boladão 0.7.2 — correção incremental

Base: 0.7.1 (328a0cbd5919b17824a48497a2b14cea2db70e4d).
Instale por cima da versão anterior (mesmo TITLE_ID BOLD00001; APP_VER 04.32).
Não desinstale jogos, nem altere saves, licenças, firmware, HEN ou CFW.
O catálogo PKGi local e o cache de capas continuam como na 0.7.1.
A fila anterior recebe backup local queue.before072.txt.

## Como usar
- X ou START ativa a ação do título selecionado. Triângulo alterna favorito.
- Com A baixando, selecione B e confirme. A recebe solicitação de pausa,
  B fica reservado; quando o worker anterior encerra, inicia B, e A fica na fila.
  Abra a transferência ativa para ver seu progresso; a seleção de um item
  da fila por X/START troca a transferência ativa.
- Triângulo solicita pausa na tela de downloads. Uma leitura HTTP em curso
  pode demorar até o timeout do servidor; indica-se pausa solicitada.
- A retomada usa Range + ETag forte. Se não houver validador ou o servidor
  devolver 200 em vez de 206, confere o prefixo salvo byte por byte antes de
  anexar novos dados. Essa conferência pode consumir novamente banda;
  se não conferir, preserva o parcial e mostra erro.
- Ao concluir, X/START prepara o PKG para o XMB. Não há preparação automática
  ocupando a transferência. O instalador nativo é confirmado pelo usuário.
- Jogos instalados são verificados pelo TITLE_ID, PARAM.SFO e EBOOT.
  Favoritos, biblioteca e instalados usam a mesma rota. Títulos comerciais
  NP e clássicos exigem abertura pelo XMB: confirme a instrução, depois
  botão PS > Sair do jogo > Jogo > título instalado. Não usa webMAN,
  remapeamento, atalhos forçados nem altera licença. O spawn genérico de
  homebrew não-NP só ocorre após encerramento normal e RSX sincronizado.
  A abertura direta de títulos comerciais não foi homologada.

## Testes
Novos testes C: test_transfer_control (A/B/A, espera de worker, visualização
do ativo sem cancelar destino, verificação e exportação); test_resume_prefix
(prefixos iguais, divergência, segmentos, EOF); test_play_policy (SFO,
identificador exato e rota). Workflow inclui demais testes do projeto,
compilação PS3DK e inspeção do pacote/ZIP.
Testes em hardware ainda necessários: alternar downloads com conexão
real, pausar e retomar em servidores com e sem ETag, abrir jogo instalado
por X/START na biblioteca/Favoritos, confirmar instalação no XMB, conferir
a apresentação em 720p. Não há garantia de execução de todos os títulos.
Nenhum jogo ou dado do console foi alterado durante o desenvolvimento.
