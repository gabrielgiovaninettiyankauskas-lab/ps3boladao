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
# PS3 Boladão 0.3.0 · Prévia nativa

## Homologação em console

1. Entre no perfil que possui o save do GTA San Andreas. No utilitário de dados salvos correspondente à edição, use Triângulo e copie o save para um pendrive quando disponível. Confira a cópia. Se a edição não oferecer uma cópia verificável, adie a homologação.
2. Instale somente o PKG do Boladão, com ID `BOLD00001`. Use a configuração atual do console.
3. Abra Bibliotecas com L1/R1 e importe uma fonte com X. Escolha um homebrew que ainda não esteja instalado. Observe a fila. Interrompa com Triângulo, reabra o app e confira a retomada. A fonte precisa confirmar um ETag forte e o intervalo para continuar do mesmo ponto.
4. Quando terminar, pressione X para preparar o PKG. No XMB, instale o arquivo cujo nome começa com BOLD00001 e abra o homebrew pelo menu Jogo. Registre modelo, firmware, tipo de desbloqueio, resolução, título e resultado.
5. Volte ao perfil original e confira que o San Andreas abre e reconhece o save. Registre apenas o resultado, sem compartilhar o save.

O app lê nomes e metadados de jogos instalados. Os downloads, a fila, os catálogos e os parciais ficam em `/dev_hdd0/game/BOLD00001/USRDIR`. A preparação no XMB cria um arquivo novo em `/dev_hdd0/packages` com nome iniciado por BOLD00001. Se o destino já existir, o app recusa a cópia. A desinstalação do Boladão pelo XMB remove os dados privados do próprio app. A cópia preparada pode continuar no Gerenciador de Pacotes.

## Fontes pessoais

A aba Bibliotecas reserva oito posições para URLs pessoais HTTPS. X importa ou atualiza, Quadrado abre a cópia local e Triângulo edita a URL. Cada fonte aceita 512 títulos e 512 KiB. IDs de arquivo usam letras minúsculas, números e hífens. O identificador PS3 tem nove caracteres. O app preserva a lista válida anterior se uma atualização falhar.

Em TSV ou CSV, use BOLADAO1 e o nome da fonte na primeira linha. As próximas linhas têm ID de arquivo, identificador PS3, nome, URL HTTPS, tamanho em bytes, região ALL/USA/EUR/JPN e SHA-256 opcional. Use 0 para tamanho desconhecido. Em CSV, campos com vírgulas ficam entre aspas.

Em JSON, use o objeto com as chaves library e items que o site oferece para Brewology e PS3 World. As entradas usam id, title_id, name, download_url, download_size_bytes, region e sha256. O catálogo comercial offline é um índice informativo. Na prévia, firmware, instalação e execução ainda precisam de validação no console.

@' | Set-Content -Encoding UTF8 $nativePath
[IO.File]::AppendAllText($nativePath,$tail,[Text.UTF8Encoding]::new($false))
@'

## Antes de testar no PS3

Faça uma cópia verificável do save do GTA San Andreas no perfil original. Consulte o roteiro em [Homologação em console](native/README.md#homologação-em-console) e o [tutorial oficial do Boladão](https://ps3boladao.netlify.app/#tutorial). A prévia 0.3.0 mantém downloads privados e prepara uma cópia com nome próprio para instalação pelo XMB.
