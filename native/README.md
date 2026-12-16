# PS3 Boladão 0.4.2 · Prévia nativa

## Abertura em etapas (0.4.2)

A 0.4.1 mostrou tela azul sem menu no PS3 físico. A 0.4.2 abre em 8 etapas na thread principal, sem thread de startup. Cada etapa muda a cor de fundo, acende um bloco a mais e grava uma linha sincronizada em `/dev_hdd0/game/BOLD00001/USRDIR/boot.log`, somente na pasta do próprio app.

| Etapa | Cor de fundo | O que faz |
| --- | --- | --- |
| 0 | azul-arroxeado | vídeo (primeira tela, antes de qualquer leitura) |
| 1 | azul-marinho | fonte e capas |
| 2 | verde-escuro | controle e callback do sistema |
| 3 | marrom | jogos instalados |
| 4 | roxo-escuro | bibliotecas locais |
| 5 | vinho | jogos do PKGi |
| 6 | petróleo | favoritos e fila |
| 7 | azul-noite | menu |

Se travar, fotografe a tela: a cor e os blocos acesos dizem a etapa. Start ou Círculo volta ao XMB durante a abertura e no menu; o botão PS continua valendo. O menu abre mesmo sem rede, sem catálogo, com catálogo corrompido ou sem PKGi. Rollback: reinstale o PKG da 0.4.1 por cima; os dados privados do app ficam na mesma pasta `BOLD00001`.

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
- Pillow e Aileron Regular. Geração do ícone e dos glifos rasterizados. https://pillow.readthedocs.io/ e https://www.dotcolon.net/font/aileron
- Backrooms: Fluorescent e Dirt Rich, de daedra000, e Nebulega, de Gadega. As páginas de publicação estão no catálogo.

## Jogos do PKGi na prévia 0.4.0

Atualize a lista no PKGi e reabra o Boladão. Em Jogos do PKGi, o app lê pkgi_games.txt e as entradas marcadas como jogo em pkgi.txt, com o formato local do PKGi. O limite é de 8.192 linhas de jogos antes da deduplicação. Escolhe uma versão por título, com prioridade aos links elegíveis e ao SHA-256 quando disponível.

Use X para ver os detalhes. A capa do GameTDB é consultada pelo ID do título aberto, com limite de 384 KiB. A ausência de capa mantém um cartão legível. Em Meus jogos, a arte vem do ICON0.PNG do título já instalado no próprio console. Quadrado atualiza a lista de instalados.

Links HTTPS diretos do catálogo local, marcados com o campo RAP vazio, podem usar a fila do Boladão. A instalação é confirmada no Gerenciador de Pacotes e o jogo abre pelo menu Jogo quando o console aceita o pacote. O Boladão não escreve na pasta do PKGi e não grava chaves ou licenças. Preserve o backup do GTA San Andreas antes do primeiro teste.
