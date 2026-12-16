# Histórico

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
