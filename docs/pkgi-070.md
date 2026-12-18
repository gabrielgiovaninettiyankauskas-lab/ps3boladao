# 0.7.0 — PKGi, pesquisa e apresentação

Atualização incremental da 0.6.9, sem alteração no mecanismo de download,
verificação, preparação de PKG, instalação nativa pelo XMB ou proteção de saves.

- A biblioteca é exclusivamente a lista local lida do PKGi. Exibe todos os jogos
  reconhecidos (incluindo versões agrupadas sob o mesmo título), sem a antiga
  seleção sugerida e sem excluir edições por relatos anteriores. A presença de
  um pacote não comprova licença nem compatibilidade; o PS3 segue validando-as.
- Sem abas de outras fontes, catálogos de referência ou seleção de plataforma;
  jogos PS1/PS2 que realmente constam no PKGi aparecem junto dos demais.
  L1/R1 alternam PKGi, Favoritos, Downloads, Meus jogos, Armazenamento,
  Meu PS3 e Tutorial. Arquivos de fontes antigas permanecem no disco; a fila
  antiga tem uma cópia antes de ser lida.
- Cima na primeira linha seleciona a pesquisa, X abre o teclado, Baixo retorna
  aos cartões. Quadrado abre a busca diretamente. A mesma navegação funciona
  com resultados vazios e resultados verticais.
- Capas apenas visíveis, uma requisição em andamento por vez, debounce de
  45 frames, cache existente, sem buscas de capa durante a digitação.
- Arte enviada pelo usuário na tela de carregamento, local e sem rede; fallback
  se a textura não estiver disponível. O progresso continua mostrando etapas reais.
- Fonte proporcional, limites de texto e sugestão visível em até oito linhas;
  limpeza usa a mesma lista de arquivos parciais para desenhar e selecionar.
- Testes de host, build e inspeção automática; instalação/lançamento e a
  apresentação de vídeo ainda precisam de teste no console físico.
