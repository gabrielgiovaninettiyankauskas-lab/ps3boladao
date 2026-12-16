# PS3 Boladão 0.5.4 · Prévia nativa

## 0.5.4: busca como modo próprio, capas que chegam ou param, design clean e sem jogos embutidos

A 0.4.3 travou em tela roxa sem PS; a 0.4.4 em tela preta com HEN; a 0.4.5 chegou ao vermelho puro mas sem o bloco branco e sem PS/Start após minutos. A 0.4.6 ficou no vermelho sem bloco: a `libtiny3d.a` do PS3DK v0.38.31 grava vértices no RSX com store de 8 bytes desalinhado (stride 20 com cor u32), congelando o hardware no primeiro quad. Na 0.4.7 o tiny3d/libfont são compilados da fonte vendorada em `native/tiny3d/` (stores voláteis de 4 bytes). A 0.4.7 abriu no PS3 físico; na 0.4.8 a escada de cores saiu e a abertura vai direto à tela de loading, mantendo a ordem provada e o log fora do caminho crítico. Acentos pt-BR vêm de fonte Latin-1 completa vendorada (Noto Sans Condensed SemiBold, OFL). Todo o 2D usa z=0 constante.

A 0.4.1 mostrou tela azul sem menu no PS3 físico; a 0.4.2 refez a abertura em 8 etapas diagnosticáveis. A 0.4.3 mantém essas etapas na thread principal, sem thread de startup, e as apresenta na tela de carregamento futurista do Boladão: porcentagem grande em dígitos neon (independente da fonte), barra com gradiente e marcas de etapa, nome da etapa e detalhe real (contagens). A porcentagem é honesta: cada etapa ocupa uma faixa fixa da barra e o número só avança pelo trabalho já feito. X pula a animação; Start ou Círculo volta ao XMB durante a abertura e no menu; o botão PS continua valendo.

Avisos não fatais da abertura são coletados e mostrados numa tela de erro futurista ao chegar em 100%, com código `BOL-BOOT-NN`, etapa e explicação; X continua para o menu. Tudo também vai para `/dev_hdd0/game/BOLD00001/USRDIR/boot.log`, somente na pasta do próprio app. PKGi ausente é opcional e não vira erro. Se o vídeo falhar (`BOL-BOOT-01`), não há como desenhar: o erro vai para o log e o app sai com código 1.

| Etapa | Porcentagem | O que faz |
| --- | --- | --- |
| 0 | 0–8% | vídeo (primeira tela, antes de qualquer leitura) |
| 1 | 8–16% | controle e callback do sistema |
| 2 | 16–24% | fonte, capas, disco e log |
| 3 | 24–38% | jogos instalados |
| 4 | 38–62% | bibliotecas locais (sub-progresso por fonte) |
| 5 | 62–84% | catálogo PKGi |
| 6 | 84–93% | favoritos e fila |
| 7 | 93–100% | armazenamento e menu |

Se travar, fotografe a tela: a porcentagem, a etapa e os blocos acesos dizem onde parou. O menu abre mesmo sem rede, sem catálogo, com catálogo corrompido ou sem PKGi. Rollback: reinstale o PKG da 0.4.2 por cima; os dados privados do app ficam na mesma pasta `BOLD00001`.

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

## Compilação reproduzível

Use Python 3.12 com Pillow 12.3.0 e o SDK Windows PS3DK v0.38.31 já extraído. O build usa o compilador diretamente e mantém as variáveis de ambiente locais ao processo.

```powershell
python build.py "<pasta do SDK>" --output "<pasta de destino>"
```

O build gera primeiro o ELF e depois a estrutura do pacote. O SELF para ensaio no emulador fica em build/boladao.fake.self.

## Créditos e procedência

- PS3DK v0.38.31 e PSL1GHT. Runtime homebrew e ferramentas de compilação. https://github.com/FirebirdTA01/PS3DK e https://github.com/ps3dev/PSL1GHT
- Tiny3D e libfont3d, de Hermes. Bibliotecas gráficas empacotadas pelo SDK. Licença do PSL1GHT conforme o projeto Tiny3D. https://github.com/granberro/tiny3d
- Pillow e Noto Sans Condensed SemiBold (subset Latin-1 em native/assets/, licença OFL). Geração do ícone e dos glifos rasterizados.

## Jogos do PKGi na prévia 0.4.0

Atualize a lista no PKGi e reabra o Boladão. Em Jogos do PKGi, o app lê pkgi_games.txt e as entradas marcadas como jogo em pkgi.txt, com o formato local do PKGi. O limite é de 8.192 linhas de jogos antes da deduplicação. Escolhe uma versão por título, com prioridade aos links elegíveis e ao SHA-256 quando disponível.

Use X para ver os detalhes. A capa do GameTDB é consultada pelo ID do título aberto, com limite de 256 KiB. A ausência de capa mantém um cartão legível. Em Meus jogos, a arte vem do ICON0.PNG do título já instalado no próprio console. Quadrado atualiza a lista de instalados.

Links HTTPS diretos do catálogo local, marcados com o campo RAP vazio, podem usar a fila do Boladão. A instalação é confirmada no Gerenciador de Pacotes e o jogo abre pelo menu Jogo quando o console aceita o pacote. O Boladão não escreve na pasta do PKGi e não grava chaves ou licenças. Preserve o backup do GTA San Andreas antes do primeiro teste.
