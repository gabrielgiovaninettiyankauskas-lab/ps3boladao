<p align="center"><img src="site/assets/social.png" alt="PS3 Boladão. Seu PS3. Um novo nível." width="850"></p>

# PS3 Boladão

[![Verificação do projeto](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml/badge.svg)](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/workflows/validacao.yml)

Central homebrew gratuita para PlayStation 3. O aplicativo reúne um catálogo inicial de três jogos independentes, busca por nome, favoritos, downloads pela conexão do console e consulta ao espaço interno.

[Site oficial e tutorial](https://ps3boladao.netlify.app/)

O site permite pesquisar o catálogo, filtrar por origem e exportar as bibliotecas em JSON. Os links de jogos continuam nas fontes originais. A aba Bibliotecas da prévia 0.1.2 consulta o catálogo que vem no instalador. A importação pelo PS3 ainda não está disponível.

## Série 0.1 — prévia

O PKG da versão de teste foi compilado e inspecionado no Windows. Instalação, abertura, controle e rede aguardam homologação no PS3 em HEN e CFW. Os três pacotes do catálogo foram baixados e verificados em um computador. O Nebulega é um port que exige os arquivos da sua própria cópia de Super Mario Galaxy preparados em um PC. A galeria receberá capturas reais após a primeira execução confirmada.

Durante o download, mantenha o app aberto. A limpeza do aplicativo remove arquivos parciais após confirmação. Para desinstalar um jogo já instalado, use o menu Jogo do PS3.

- [Instruções para instalar, usar e compilar](native/README.md)
- [Pré-release 0.1.1 com PKG, ZIP e SHA-256](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/releases/tag/v0.1.1-preview)
- [Roteiro de teste no console](docs/homologacao.md)
- [Revisão de segurança](docs/seguranca.md)
- [Histórico](CHANGELOG.md)

## Desenvolvimento

O código nativo em C fica em `native/`. A compilação usa PS3DK v0.38.31, Python 3.12 e Pillow 12.3.0. O site estático fica em `site/` e usa Node 22 ou superior. Rode `npm run build` para gerar `dist/` e `npm test` para validar o HTML de produção.

O projeto não precisa de segredos para publicar o site. A Netlify acompanha a branch `main`, usa `netlify.toml` e aplica o domínio HTTPS de produção nas URLs de indexação.

## Créditos

PS3DK, PSL1GHT, Tiny3D e libfont3d fornecem as ferramentas e o runtime homebrew. Pillow e Aileron Regular foram usados para rasterizar a tipografia e o ícone do app. Cada item do catálogo aponta para a respectiva página de publicação. O projeto é independente da Sony.
## Catálogo comercial de PS3

A página `/comercial.html` e o arquivo `/bibliotecas/comercial.json` usam os nomes e identificadores do relatório de plataforma do Wikidata (CC0). São fichas informativas. As bibliotecas de homebrew continuam oferecendo os links verificados dos autores.

Para atualizar o snapshot, execute `python3 scripts/import-wikidata.py` e, em seguida, `npm test` e `npm run build`. A ação Atualizar catálogo comercial pode executar esse processo na branch `catalogo-comercial` para revisão antes da publicação. A compilação de produção usa o snapshot versionado.
