<p align="center"><img src="site/assets/social.png" alt="PS3 Boladão. Seu PS3. Um novo nível." width="850"></p>

# PS3 Boladão

[![Verificação do projeto](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml/badge.svg)](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml)

Central homebrew para PS3. A prévia 0.4.3 traz a tela de carregamento futurista do Boladão, com porcentagem real de 0% a 100% ligada às etapas da abertura e tela de erro que diz o que falhou (código `BOL-BOOT-NN`), mantendo fontes Brewology e PS3 World, oito fontes pessoais, catálogo comercial informativo, aba do PKGi, fila persistente e download verificado quando a fonte fornece SHA-256.

- [Baixar a prévia 0.4.3 e conferir o SHA-256](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.3-preview)
- [Rollback: prévia 0.4.2](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.2-preview)
- [Site oficial e tutorial](https://ps3boladao.netlify.app/#tutorial)
- [Roteiro de homologação e configuração das fontes](native/README.md)
- [Histórico](CHANGELOG.md)

Instalação, navegação, rede e execução em HEN e CFW ainda precisam de ensaio físico. A 0.4.1 mostrou tela azul sem menu no PS3 físico; a 0.4.2 refez a abertura em 8 etapas diagnosticáveis e a 0.4.3 transforma essas etapas na tela de carregamento com porcentagem, barra neon e tela de erro, gravando `boot.log` somente na pasta do app e mantendo Start/Círculo para voltar ao XMB durante a abertura.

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

A prévia 0.4.0 acrescenta a aba Jogos do PKGi, as capas na ficha do jogo e os ícones dos títulos já instalados. A 0.4.1 tentou corrigir a tela preta e mostrou tela azul sem menu. A 0.4.2 refaz a abertura em etapas diagnosticáveis, sem thread de startup. A 0.4.3 adiciona a tela de carregamento futurista com porcentagem real e a tela de erro com código. [Release 0.4.3](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.3-preview) · [Release 0.4.2 (rollback)](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.2-preview) · [Release 0.4.0](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.4.0-preview).
