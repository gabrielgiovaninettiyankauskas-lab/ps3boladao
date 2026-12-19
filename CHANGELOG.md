## 0.7.4 (prévia)
- Favoritos com cópia de recuperação e remoção pela ficha ou lista. Triângulo também em Meus jogos para itens reconhecidos.
- JOGAR NO XMB distingue títulos do sistema de execução local. Confirmar retorna pelo encerramento normal.
- Limpeza distingue arquivos locais, instaladores do XMB e jogos. Confirmação individual e proteção das transferências.
- Segundo plano experimental por SELECT na ficha de pacotes elegíveis. Cria tarefa para o gerenciador do PS3, sem reinicialização automática. Aguardando teste físico.

## 0.7.3 (prévia)
- Navegação com sete seções visíveis, foco realçado e rodapé sensível à seleção. A busca conserva o resultado escolhido ao voltar da ficha.
- Títulos ajustados pela largura dos glifos. Capas sob demanda com o cache atual e cinco texturas, economizando 720 KiB em relação à 0.7.2.
- Downloads com painel de progresso, taxa média, estimativa de tempo restante, fila paginada e distinção entre pausa solicitada, pausa concluída e preparação do pacote.
- Mantidos o catálogo PKGi, a imagem de abertura, a transferência e as rotas de instalação e execução. Testes de console em docs/interface-073.md.

## 0.7.2 (prévia)
- START confirma a ação do jogo, inclusive a partir dos Favoritos; rota de execução centralizada e identificação exata do PARAM.SFO.
- Troca de transferências aguarda encerramento seguro, preserva arquivo parcial e não perde a próxima seleção. Preparação do PKG passa a ser explícita.
- Retomada usa Range/ETag quando disponíveis ou compara o prefixo salvo antes de acrescentar dados; divergência preserva o arquivo.
- Visual, biblioteca PKGi, capas e identidade do aplicativo preservados. Jogos comerciais permanecem na rota segura do XMB; teste físico pendente.

## 0.6.0 (prévia)
- Catálogo informativo público multigeração, contagem de fichas, acesso à ficha de pacote correspondente.

## 0.5.9 (prévia)
- Abas PS1/PS2/PS3, contagens, deduplicação por geração e importação local de catálogos autorizados.
- Capas com proporção corrigida, PNG local e espera de rede reduzida; preservação do fluxo 0.5.8.

# Histórico

## 0.5.4-preview

- nome completo sem reticências em cartões/listas/sugestões/ficha, capa casada por TITLE ID com cache novo (capa errada da 0.5.3 não volta), cadeia de capas com variante US e disco do Far Cry 4/Blood Dragon, tile maior com resize bilinear, teclado com ações largas e ajuda fora da lista, X na sugestão abre o jogo, tela do jogo com versões só PT/EN e download da melhor instalável (HTTPS direto, RAP vazio; licença mostrada honestamente, sem baixar), botão Jogar verde e símbolozinho de instalar. Aguardando teste físico; rollback público 0.4.2.

## 0.5.3-preview

- Busca como modo próprio: navegar na vitrine não digita letra. Cima seleciona a caixa Pesquisar; X nela ou Quadrado abre o teclado na tela (A-Z/0-9/espaço/apagar/limpar/buscar), com termo no topo e sugestões top10 ao vivo. Buscar abre a lista vertical; Círculo cancela e restaura o termo anterior.
- Capas que chegam ou param: a cadeia antiga começava por `coverM`, que não é leve (60-646 KB e 404 nos IDs digitais dos destaques). Agora começa pela capa leve `cover` (160x184, ~12-19 KB), com fallback HTTP só para arte pública do GameTDB e ID de disco conhecido dos destaques. Timeout de 2,5 s, uma por vez, 3 visíveis, cache positivo/negativo novo (`.miss053`), motivo no boot.log e arte gerada com nome do jogo quando indisponível.
- Design clean: loading e inicial em paleta slate/ciano dessaturada, hierarquia clara, porcentagem/barra elegantes, CPU/RSX discretos no cabeçalho, fonte na proporção certa, margens seguras e nada sobreposto.
- Sem jogos iniciais embutidos: os 7 títulos independentes e suas capas saíram do app/pacote. Vitrine, busca, destaques e contagens usam só o catálogo lido no console; Meus jogos usa só instalados. Catálogo PS3 de fichas continua separado e honesto.
- Mantém sem lag, destaques GTA IV/Far Cry 3/Black Flag, temperatura, baixar/jogar, PKGi somente leitura e GTA do amigo intocado. Não homologada: aguardando teste físico.

## 0.5.2-preview

- Desempenho (lag físico da 0.5.1 ao selecionar): lista de jogos e sugestões em cache (só recalculam quando busca/aba/filtro muda) e rank de destaque pré-calculado uma vez na leitura do catálogo. Antes a lista era remontada a cada frame normalizando ~3 mil nomes.
- Capas sem travar: uma busca por vez, só dos 3 cards da página ou do item focado, debounce de ~1,5 s após parar de navegar, respiro entre buscas, cancelamento ao trocar de página, placeholder com iniciais instantâneo e cache negativo em disco (não busca de novo o que falhou, por 7 dias). Sugestões só buscam a capa da focada.
- Capa leve na lista/vitrine (coverM do GameTDB, com queda para a original se não existir); capa original na ficha do jogo.
- Design clean: loading calmo sem grade/partículas, fonte sem alongamento (avanço 2/3), pixel só nos ícones dos botões, margens seguras para qualquer TV.
- Jogar direto: X em jogo instalado (ficha ou Meus jogos) abre o jogo pelo mecanismo do LV2, com erro nomeado se falhar; fluxo baixar 0-100% -> verificar -> instalar pelo XMB -> Meus jogos -> Jogar.
- Destaques corrigidos: Far Cry 3 Blood Dragon não toma mais o lugar do Assassin's Creed Black Flag (casava o prefixo "far cry 3"); ordem GTA IV, Far Cry 3, Black Flag (variantes IV/4, com/sem apóstrofo), GTA V, Blood Dragon. O boot.log registra quais destaques estão no catálogo lido e qual falta.

## 0.5.1-preview

- Busca com sugestões ao vivo: ao inserir letras, até 10 jogos que começam com/contêm o termo (ex.: ASSA traz Assassin's Creed na frente), navegáveis com Esq/Dir e L2/R2, cada sugestão com capa.
- X numa sugestão abre a lista vertical de resultados: um jogo embaixo do outro, com foto, nome, região, tamanho e status; Cima/Baixo navega, Esq/Dir pagina, X abre o jogo, Círculo volta às sugestões.
- Capas em tudo: slots de capa de 3 para 10, prefetch das linhas/sugestões visíveis, cache em disco em USRDIR/covers e fallback com iniciais.
- Fonte nova larga e legível na TV: Noto Sans SemiBold (subset Latin-1, célula 24x36) no lugar da Condensed estreita; acentos pt-BR completos com trava de regressão.
- QA de layout: truncamento elegante com reticências, nenhum texto fora da caixa (teste host de largura vs caixa), margens seguras.
- Mantém destaques GTA IV/Far Cry 3/Black Flag/GTA V com capa, filtro só jogo que funciona, download 0-100% real só HTTPS com RAP vazio e temperatura CPU/RSX.

## 0.5.0-preview

- Teste físico da 0.4.9 (2026-12-16): o parser funcionou — "Vitrine PKGi | 3165 jogos sem duplicados". Problemas visíveis na foto: primeiros cards eram DEMO, cards sem capa (gradiente genérico) e lista alfabética crua sem destaques. Pedido do usuário: só jogo que funciona no PS3, primeiros com foto/capa, Far Cry/GTA IV/GTA V na lista inicial, lista mais bonita com pesquisa.
- Filtro "só jogo que funciona": demo/trial/PSX/PS2/PSP/DLC/tema/avatar/update excluídos pelo nome e pelo TITLE ID de demo (NPxB9xxxx), mesmo quando o type não identifica; dedup mantido; contagem honesta na tela (jogos sem duplicados e quantos são instaláveis pelo Boladão). Item com RAP preenchido continua fora da fila e aparece como "Consultar no PKGi".
- Destaques na abertura: GTA V, GTA IV, Far Cry 4/3/2/Blood Dragon e outras grandes franquias encontradas no catálogo lido no console aparecem primeiro, com capa; depois os instaláveis, depois os de consulta. Destaque ausente do catálogo simplesmente não aparece — nada é inventado.
- Capas de verdade nos 3 cards visíveis: busca online por TITLE ID (GameTDB, fonte já prevista no projeto) com debounce, uma por vez, cache em disco em `USRDIR/covers/<TITLE_ID>.argb` (pasta do app) para reabrir sem rede; ICON0 de instalado e capa embarcada continuam valendo. Sem capa ainda, o card mostra as iniciais do título — nunca o gradiente genérico "Jogo PS3".
- Lista mais bonita: caixa de pesquisa visível com consulta e letra atual, página/total, região e tamanho no card, status de instalação claro.
- Mantém acentos, boot com loading %, diagnóstico, somente leitura no PKGi, fila só HTTPS com RAP vazio e o GTA do amigo intocado. Não homologada: aguardando teste físico.

## 0.4.9-preview

- Teste físico da 0.4.8 (2026-12-16): acentos corrigidos (BOLADÃO, Início, nível, Seções, Círculo), boot direto no loading funcionou e o diagnóstico visível revelou o problema exato: "PKGi achado em /dev_hdd0/game/NP00PKGI3/USRDIR, mas 0 jogos lidos. Arquivos: pkgi.txt | 3932 linhas | 951 KB" — o arquivo existe, mas o parser rejeitou todas as linhas.
- Leitor PKGi reescrito tolerante aos formatos reais: autodetecção de delimitador (vírgula, ponto e vírgula, pipe, tab), cabeçalho na primeira linha, dbformat.txt com rótulos alternativos (TITLE ID, TYPE, espaços/BOM/CRLF/aspas), formatos sem contentid usando TITLE ID (o PKGi aceita e gera id fictício), contentid/TITLE ID/nome/URL localizados em qualquer coluna, type textual (game/games) e, quando nenhum jogo tipo 1 existe no arquivo, aceitação de type 0/desconhecido sinalizada no diagnóstico em vez de zerar a vitrine.
- Diagnóstico decisivo: com arquivo presente e 0 jogos, a tela mostra o motivo dominante da rejeição (formato/tipo/contentid/nome, com contadores) e a primeira linha mascarada sem URL nem chave/RAP; o boot.log registra os contadores.
- Mantém acentos, boot direto com loading %, vitrine, proteções de escrita, somente leitura no PKGi e fila só HTTPS com RAP explicitamente vazio. Não homologada: aguardando teste físico e confirmação do GTA San Andreas + save.

## 0.4.8-preview

- Sucesso físico da 0.4.7 (2026-12-16): o app abriu no PS3 real (Tutorial, 145,62 GB livres, navegação L1 até Catálogo PS3/Meus jogos; PKGi NP00PKGI3 01.30 instalado). A correção de alinhamento do tiny3d vendorado está provada no hardware.
- Acentos pt-BR corrigidos de ponta a ponta: a causa era a fonte padrão do Pillow (Aileron), sem glifos acentuados (caixinhas .notdef). Agora os glifos vêm de subset vendorado Noto Sans Condensed SemiBold (OFL, Latin-1 completo, célula 20×32), com trava no build que falha se um acento virar caixinha, e teste de host da conversão UTF-8→Latin-1 com strings reais da UI.
- Escada diagnóstica de cores removida: abertura direta na tela de loading futurista com porcentagem real, mantendo a ordem provada (vídeo → callback/pad → fonte/capas → disco/log fora do caminho crítico), boot.log e tela de erro BOL-BOOT.
- Vitrine: Início e Jogos do PKGi mostram o catálogo PKGi lido no console (sem duplicados, com busca/paginação e capa do item em foco). Sem PKGi legível, estado vazio honesto com diagnóstico visível (pastas verificadas, arquivos, linhas, tamanho) em Início, Bibliotecas e Meu PS3 — sem inventar jogos nem fontes.
- Leitor PKGi endurecido: procura também em outras pastas de app com os arquivos do catálogo e raízes USB (somente leitura), e dbformat.txt inválido/com BOM cai para o formato padrão em vez de zerar o catálogo.
- Catálogo PS3 (2423 fichas Wikidata): capa do item selecionado quando o jogo existe no console (instalado/PKGi/biblioteca), status/região/tamanho no painel e códigos QID crus escondidos. Tutorial com layout espaçado e legível.
- Regras mantidas: fila só HTTPS direto com RAP vazio, sem contornar DRM/licenças, escrita só na pasta do app. Não homologada: aguardando navegação completa, sair/reabrir e GTA San Andreas + save no PS3 físico.

## 0.4.7-preview

- Teste físico da 0.4.6 (2026-12-16): tela vermelha sem bloco — só o `Clear` chega à TV, o primeiro frame com quad nunca é apresentado, como na 0.4.1 (azul), 0.4.3 (roxo) e 0.4.5 (vermelho).
- Causa encontrada na biblioteca: a `libtiny3d.a` pré-compilada do PS3DK v0.38.31 grava vértices na memória do RSX com store de 8 bytes (`std`); com cor u32 o stride do vértice é 20 bytes, então a posição do segundo vértice cai desalinhada (offset 20) em memória cache-inibida — exceção de alinhamento no hardware real.
- Correção: tiny3d/libfont agora são compilados da fonte vendorada em `native/tiny3d/` (upstream wargio/tiny3D, commit `f4ff639`, "Fix RSX vertex aligned stores"), que grava cada valor com store volátil de 4 bytes, com `-mstrict-align`. O código de desenho do app (idêntico ao sample oficial `sprites2D`) não mudou.
- Mantém escada de cores/blocos, loading com porcentagem, tela de erro `BOL-BOOT-NN` e proteções de escrita. Não homologada: aguardando teste físico.

## 0.4.6-preview

- Teste físico da 0.4.5 (2026-12-16): tela vermelha chegou à TV (vídeo e pacote funcionam no HEN), mas sem o bloco branco, sem responder ao PS/Start, mesmo após minutos. Entre o vermelho puro e o laranja havia o primeiro quad (bloco), a espera de 50 frames e o `fopen(boot.log)` com `fsync` por linha.
- Escada refinada: vermelho puro sem bloco (só vídeo), rosa com 1 bloco (primeiro quad), callback (amarelo, 2), controle (verde, 3), fonte (ciano, 4), capas (azul, 5), disco (roxo, 6) e log por último (laranja, 7), fora do caminho crítico (buffer em memória, sem fsync por linha). Congelar no vermelho sem bloco = primeiro quad/Project2D/Flip; congelar numa cor = a ação do degrau seguinte não terminou.
- O boot não depende mais do log: linhas em buffer de memória, arquivo aberto só no último degrau (com `mkdir` tolerante da USRDIR), sem `fsync` por linha (um ao concluir a abertura e um ao encerrar).
- Mantém loading com porcentagem, tela de erro `BOL-BOOT-NN` e proteções de escrita. Não homologada: aguardando teste físico.

## 0.4.5-preview

- Teste físico da 0.4.4 (2026-12-16): com o HEN ativado, tela totalmente preta ao abrir, sem retorno ao XMB — nem o passo diagnóstico vermelho apareceu. A mudança da 0.4.4 (log+callback+pad antes do vídeo) não resolveu e pode ter exposto hang pré-vídeo; nos samples tiny3d, pad/callback vêm depois do init de vídeo.
- Escada mínima de isolamento: a primeira coisa do processo é só vídeo (`tiny3d_Init` + Clear vermelho + Flip, sem log/callback/pad/disco); depois um degrau por variável — log (laranja), callback (amarelo), controle (verde), fonte (ciano), capas (azul), disco (roxo) — cor saturada distinta, blocos brancos = degrau+1, ~1 s por degrau, log sincronizado antes/depois de cada ação. X pula o degrau; Start/Círculo/PS sai quando controle/callback já existem.
- Depois da escada, loading futurista com porcentagem real, tela de erro `BOL-BOOT-NN`, `boot.log` só na pasta do app e proteções de escrita, como antes. Não homologada: aguardando teste físico.

## 0.4.4-preview

- Teste físico da 0.4.3 (2026-12-16): tela roxa uniforme ao abrir, sem logo/porcentagem e sem responder ao botão PS — travamento duro, mesma família da tela azul da 0.4.1. Publicação da 0.4.3 pausada; `main`/site seguem na 0.4.2.
- Callback do sistema, controle e `boot.log` agora são registrados/abertos **antes** do `tiny3d_Init` (antes: etapa 2, depois dos primeiros Flip e das alocações RSX).
- Sequência diagnóstica do pipeline de desenho antes de fonte/textura/disco: 5 passos com cor de fundo distinta e blocos grandes (só Clear+Flip; um quad branco sem blend; frame completo com blend; muitos quads; tela de loading em 0%), cada um gravado no `boot.log` antes e depois. X pula; Start/Círculo/PS sai.
- Todo o desenho 2D usa z=0 constante (mesmo z da fonte), para a ordem de desenho ser a ordem de pintura no depth test LEQUAL do tiny3d.
- Fundo da tela de carregamento com bem menos quads por frame (sem scanlines, grade e partículas reduzidas), cortando comandos RSX por frame.
- Mantém loading com porcentagem real, tela de erro `BOL-BOOT-NN`, `boot.log` só na pasta do app e as proteções de escrita. Não homologada: aguardando teste físico.

## 0.4.3-preview

- Tela de carregamento futurista do PS3 Boladão: fundo azul-noite/violeta com grade, partículas e scanlines, logo, porcentagem grande em dígitos neon (visível mesmo se a fonte falhar), barra larga com gradiente ciano→violeta, brilho na ponta e marcas das 8 etapas.
- Porcentagem honesta, ligada às etapas reais da abertura (vídeo 0–8, fonte/capas 8–16, controle 16–24, instalados 24–38, bibliotecas 38–62 com sub-progresso por fonte, PKGi 62–84, favoritos/fila 84–93, menu 93–100). Nunca mostra 100% antes de terminar; X pula a animação, Start/Círculo volta ao XMB.
- Tela de erro futurista: avisos não fatais da abertura (fonte, capas, controle, callback, jogos instalados, biblioteca corrompida, memória do PKGi, armazenamento) são coletados e mostrados ao chegar em 100%, com código `BOL-BOOT-NN`, etapa, explicação em português e o caminho do `boot.log`. X continua para o menu; Círculo/Start volta ao XMB. PKGi ausente é opcional e não vira erro.
- Diagnóstico da 0.4.2 preservado: etapas na thread principal, `boot.log` sincronizado somente em `BOLD00001/USRDIR`, blend/alpha por frame, stacks explícitas. Nenhum jogo, save ou licença é alterado.
- Teste de host novo para o mapa etapa→porcentagem e códigos de erro. Aguardando confirmação em PS3 físico; a 0.4.2 continua publicada para rollback.

## 0.4.2-preview

- Inicialização determinística em 8 etapas na thread principal, sem thread de startup: cada etapa muda a cor de fundo, acende um bloco e grava uma linha sincronizada em `boot.log`, somente na pasta do próprio app (`BOLD00001/USRDIR`). Uma foto da tela ou o log identificam onde parou.
- Alpha test e blend reativados depois de cada `tiny3d_Clear`, como no sample oficial do tiny3d; na 0.4.1 o Clear desligava os dois a cada frame.
- Stack explícita de 512 KiB nas threads de download/exportação (o padrão do SDK é 64 KiB) e 1 MiB na thread principal; arrays de índices fora da pilha.
- O menu abre mesmo sem rede, sem catálogo, com catálogo corrompido ou sem PKGi. Fonte de biblioteca acima de 512 títulos mantém os primeiros 512 em vez de ser descartada.
- Testes de host com catálogos sintéticos de 100, 1000, 5000 e 10000 registros (PKGi trunca em 8192 e sinaliza), catálogo ausente e corrompido.
- Aguardando confirmação em PS3 físico. A 0.4.1 continua publicada para rollback.

## 0.4.1-preview

- A primeira tela é exibida antes da leitura do disco. O inventário local e o catálogo do PKGi são carregados em segundo plano.
- Start ou Círculo volta ao XMB durante o carregamento. A memória do catálogo PKGi é reservada sob demanda.

## 0.4.0-preview

- Ícone do CJ no XMB e aba de jogos do PKGi em modo de leitura, com deduplicação, busca e paginação.
- Entradas com pacote HTTPS direto elegível usam a fila existente. A instalação continua no Gerenciador de Pacotes.
- Ícones dos títulos instalados disponíveis em Meus jogos e consulta de capa por ID na ficha selecionada.

## 0.3.0-preview

- Downloads e parciais isolados na pasta do app. A preparação manual para o XMB cria um PKG com nome identificado e recusa arquivos já existentes.
- Bloqueio de download ou preparação quando o ID do título já ocupa uma pasta no console.
- Oito fontes pessoais, JSON/CSV/TSV, deduplicação na origem e lista geral, até 512 títulos por fonte.
- Catálogo comercial informativo também no app, com consulta offline, busca e paginação.
- SHA-256 verificado quando informado pela fonte. Instalação e execução seguem pelo XMB e aguardam teste físico.

## 0.2.0-preview

- Brewology e PS3 World podem atualizar o catálogo com X. Há dois espaços para fontes pessoais HTTPS e uma cópia local para falhas de rede.
- Busca na biblioteca selecionada, filtro por região e indicação de instalação detectada.
- Fila salva no disco. A retomada reutiliza parciais quando o servidor fornece um ETag forte e confirma o intervalo solicitado.
- O instalador, a navegação, a atualização e os downloads aguardam homologação em PS3 físico.

## 0.1.3-preview

- Importação automatizada de PKGs selecionados de PS3 World, com leitura integral, validação estrutural, identificador e SHA-256.
- Ícones do menu dentro do app para os títulos com arte verificada, lidos sob demanda em três espaços de textura reutilizáveis. Os outros títulos usam cartões com categoria e autor.
- Os favoritos da prévia anterior continuam sendo lidos quando o catálogo inicial cresce.
- A importação remota pelo console e a homologação física continuam pendentes.

## 0.1.2-preview

- O site permite pesquisar por nome, filtrar por biblioteca e baixar as listas JSON de Brewology e PS3 World. Os arquivos contêm metadados e links para os pacotes dos autores.
- No PS3 Boladão, a aba Bibliotecas filtra o catálogo incluído no instalador e mostra a quantidade de conteúdos por origem. A tela Meu PS3 informa o espaço livre e sinaliza os dados do sistema que ainda não identifica.
- O botão X retorna ao menu do PS3 após confirmação quando um pacote foi baixado ou um jogo foi identificado como instalado.
- A importação remota no console, as capas dentro do app e a identificação de HEN/CFW continuam pendentes.

## 0.1.1-preview

- Verifica a estrutura, o tamanho e o identificador do título antes de aceitar um PKG do catálogo. Um arquivo truncado no disco deixa de ser exibido como concluído.
- Corrige os identificadores de Dirt Rich e Nebulega no catálogo e registra o tamanho e SHA-256 dos pacotes baixados das fontes em um computador.
- Explica o requisito de arquivos próprios do Nebulega e o cuidado com o save do Dirt Rich.
- A instalação e a rede continuam aguardando teste em PS3 físico.

## 0.1.0-preview

- Primeira compilação nativa para PowerPC64 e pacote PKG conferido por extração.
- Catálogo inicial, pesquisa, favoritos, fila interna, downloads HTTPS no console, inventário e limpeza de arquivos parciais.
- Site e guia de instalação em português, página 404, metadados de compartilhamento e configuração Netlify.
- Homologação física de HEN, CFW e XMB pendente.
 
## Catálogo web comercial

- Adiciona fichas informativas de títulos de PS3 a partir do Wikidata e mantém as bibliotecas de homebrew.

## 0.6.8 (prévia)
- Preparação automática do PKG, atalho de instalação nativa opcional e foco no jogo instalado ao reabrir.
- Mantém os catálogos e as proteções da 0.6.7. Teste físico pendente.

## 0.6.9 (prévia)
- Corrige callback de saída e espera sem limite do RSX; desativa atalho experimental até validação física.
- Preserva PKGs e cataloga diagnóstico de encerramento.

## 0.7.0 (prévia)
- Biblioteca PKGi completa, controles de pesquisa corrigidos, capas sob demanda, carregamento com retrato e tipografia proporcional.
- Preserva os mecanismos de download, preparação e encerramento da 0.6.9.

## 0.7.1 — Fila de downloads e favoritos
- Alternância segura de transferências, fila selecionável e retomada sem duplicação.
- Retorno à busca, favoritos pelo triângulo e foco na ação Jogar.
- Instruções explícitas de lançamento pelo XMB para títulos NP; validação do PS3 preservada.
