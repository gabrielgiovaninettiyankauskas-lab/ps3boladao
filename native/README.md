# PS3 BOLADÃO 0.1

Seu PS3. Um novo nível.

Esta é a primeira compilação nativa de teste. O PKG contém o executável PowerPC64, o ícone do XMB e os metadados com o identificador BOLD00001. O instalador e todos os arquivos contidos nele passaram por verificação estrutural no Windows. O arranque e a instalação ainda precisam de teste no PS3.

## Instalação para teste

1. Confira o SHA-256 fornecido no arquivo .sha256.
2. Coloque o PKG na raiz de um pendrive FAT32 e conecte-o ao PS3 já configurado para homebrew.
3. Se o console usa HEN, habilite-o como de costume.
4. No menu Jogo, abra o Gerenciador de Pacotes, selecione Instalar Arquivos de Pacote e escolha o arquivo no pendrive.
5. Abra PS3 BOLADÃO pelo XMB e use o tutorial exibido na primeira execução.

Use L1 e R1 para percorrer as seções. Use o direcional para navegar, X para confirmar, Círculo para voltar e Start para sair. A busca tem uma entrada por letras pelo controle. O catálogo vem com links para três jogos independentes distribuídos por Brewology e PS3 World. Os PKGs dos jogos são baixados pela rede do console.

O download exige que o aplicativo fique aberto. Quando terminar, o PKG é gravado em /dev_hdd0/packages e o app indica a instalação pelo Gerenciador de Pacotes do XMB. O painel Limpeza pode apagar, após confirmação, os arquivos parciais criados para os itens deste catálogo. Para desinstalar jogos instalados, use o comando Excluir do próprio XMB.

## Escopo desta compilação

O executável implementa a interface escura em português, menu pelo controle, busca local, favoritos persistentes, catálogo pré-carregado, download interno em HTTPS, fila durante a sessão, barras baseadas em bytes, velocidade e tempo restante, verificação estrutural do arquivo, estimativa conservadora de espaço, leitura do espaço livre, inventário local por PARAM.SFO, limpeza confirmada, diagnóstico local e tutorial.

O catálogo apenas referencia arquivos externos. A disponibilidade pelo PS3, a compatibilidade HTTPS dos servidores com o firmware e a instalação dos jogos precisam de ensaios de rede e de console. O SHA-256 da entrega cobre o próprio instalador. As entradas do catálogo ainda não têm SHA-256 verificado.

Permanecem pendentes as capas oficiais, catálogo remoto e importação pelo controle, retomada HTTP, persistência da fila, integração com fila nativa e segundo plano, tamanhos por jogo instalado, desinstalação dentro do app, atualização automática, diagnóstico de firmware, exportação de logs e homologação de resolução, HEN e CFW.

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

## Fontes no console

Em Bibliotecas, X importa Brewology, PS3 World ou uma das duas fontes pessoais. Quadrado abre a cópia local. Cadastre a URL HTTPS com X no botão vazio ou edite com Triângulo. A atualização usa um snapshot TSV de até 256 entradas e 256 KiB. O formato tem cabeçalho BOLADAO1 seguido de tabulação e nome da biblioteca. Cada linha seguinte tem seis campos separados por tabulações e termina em quebra de linha, na ordem ID do arquivo, título PS3 de nove caracteres, nome, URL HTTPS do PKG, tamanho em bytes (0 quando desconhecido), região (ALL, USA, EUR ou JPN). IDs de arquivo usam letras minúsculas, números e hífens. A lista deve apontar para conteúdo que você tem autorização para distribuir.

Em Downloads, X tenta de novo, Triângulo interrompe o download ativo e Quadrado remove a entrada interrompida da fila. Um PKG parcial só é reutilizado se o servidor confirmar o intervalo e o ETag forte do mesmo arquivo. O PS3 Boladão verifica a estrutura do PKG e o identificador do título. O Gerenciador de Pacotes do XMB é responsável pela instalação.
