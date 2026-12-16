<p align="center"><img src="site/assets/social.png" alt="PS3 Boladão. Seu PS3. Um novo nível." width="850"></p>

# PS3 Boladão

[![Verificação do projeto](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml/badge.svg)](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml)

Central homebrew para PS3. A 0.4.7 abriu no PS3 físico corrigindo o desenho (tiny3d/libfont compilados da fonte com stores de vértices alinhados no RSX). A prévia 0.5.4 deixa a busca como modo próprio com teclado na tela (navegar não digita), corrige a cadeia de capas para a capa leve real do GameTDB com parada limpa e arte gerada, faz passe de design clean no loading/inicial e remove os 7 jogos iniciais embutidos (vitrine só do catálogo lido no console; Meus jogos só instalados). A 0.5.2 corrigiu o lag da 0.5.1; a 0.5.1 trouxe busca com sugestões top10 ao vivo e lista vertical de resultados com capa em tudo, fonte larga e legível na TV e QA de layout sem texto fora da caixa; a 0.5.0 fez a vitrine só com jogo de PS3 que funciona (demo/trial/PSX/DLC fora), destaques Far Cry/GTA IV/GTA V na abertura quando estão no catálogo do console, capas nos cards com cache e pesquisa visível. A 0.4.9 provou no PS3 físico a leitura do catálogo PKGi (3165 jogos sem duplicados); a 0.4.8 corrigiu os acentos pt-BR e o boot direto no loading futurista com porcentagem real e tela de erro BOL-BOOT. Mantém fontes Brewology e PS3 World, oito fontes pessoais, catálogo comercial informativo, fila persistente e download verificado quando a fonte fornece SHA-256.

- Prévia 0.5.4 aguardando confirmação física para publicação; rollback público: [0.4.2](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.2-preview)
- [Rollback: prévia 0.4.2](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.2-preview)
- [Site oficial e tutorial](https://ps3boladao.netlify.app/#tutorial)
- [Roteiro de homologação e configuração das fontes](native/README.md)
- [Histórico](CHANGELOG.md)

Instalação, navegação, rede e execução em HEN e CFW ainda precisam de ensaio físico. A 0.4.1 mostrou tela azul sem menu no PS3 físico; a 0.4.2 refez a abertura em 8 etapas diagnosticáveis e a 0.4.3 transformou essas etapas na tela de carregamento com porcentagem, barra neon e tela de erro, mas travou na tela roxa uniforme no PS3 físico, sem responder ao botão PS. A 0.4.4, com callback/controle antes do vídeo, travou em tela totalmente preta com o HEN ativado. A 0.4.5 voltou à ordem dos samples tiny3d (vídeo primeiro) e chegou à tela vermelha no PS3 físico, mas sem o bloco branco e sem responder ao PS/Start após minutos. A 0.4.6 ficou no vermelho sem bloco, isolando o primeiro quad. A 0.4.7 corrige a causa (store de vértice desalinhado na libtiny3d pré-compilada) compilando o tiny3d da fonte corrigida.

## Desenvolvimento

O código nativo em C fica em `native/`. A compilação usa PS3DK v0.38.31, Python 3.12 e Pillow 12.3.0. O site estático fica em `site/` e usa Node 22 ou superior. Rode `npm run build` para gerar `dist/` e `npm test` para validar o HTML de produção.

O projeto não precisa de segredos para publicar o site. A Netlify acompanha a branch `main`, usa `netlify.toml` e aplica o domínio HTTPS de produção nas URLs de indexação.

## Créditos

PS3DK, PSL1GHT, Tiny3D e libfont3d fornecem as ferramentas e o runtime homebrew. Pillow e Aileron Regular foram usados para rasterizar a tipografia e o ícone do app. Cada item do catálogo aponta para a respectiva página de publicação. O projeto é independente da Sony.
## Catálogo comercial de PS3

A página `/comercial.html` e o arquivo `/bibliotecas/comercial.json` usam os nomes e identificadores do relatório de plataforma do Wikidata (CC0). São fichas informativas. As bibliotecas de homebrew continuam oferecendo os links verificados dos autores.

Para atualizar o snapshot, execute `python3 scripts/import-wikidata.py` e, em seguida, `npm test` e `npm run build`. A ação Atualizar catálogo comercial pode executar esse processo na branch `catalogo-comercial` para revisão antes da publicação. A compilação de produção usa o snapshot versionado.

## Antes de testar no PS3

Faça uma cópia verificável do save do GTA San Andreas no perfil original. Consulte o roteiro em [Homologação em console](native/README.md#homologação-em-console) e o [tutorial oficial do Boladão](https://ps3boladao.netlify.app/#tutorial). A prévia mantém downloads privados e prepara uma cópia com nome próprio para instalação pelo XMB.

A prévia 0.4.0 acrescenta a aba Jogos do PKGi, as capas na ficha do jogo e os ícones dos títulos já instalados. A 0.4.1 tentou corrigir a tela preta e mostrou tela azul sem menu. A 0.4.2 refaz a abertura em etapas diagnosticáveis, sem thread de startup. A 0.4.3 adicionou a tela de carregamento futurista com porcentagem real e a tela de erro com código, mas travou na tela roxa no PS3 físico. A 0.4.4 travou em tela preta com HEN. A 0.4.5 chegou ao vermelho sem bloco no PS3 físico. A 0.4.6 isolou o primeiro quad e ficou no vermelho sem bloco. A 0.4.7 corrige o desenho compilando o tiny3d/libfont da fonte com stores alinhados. [Release 0.4.7](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.7-preview) · [Release 0.4.2 (rollback)](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.2-preview) · [Release 0.4.0](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.0-preview).
