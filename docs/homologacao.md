# Homologação da prévia 0.5.4

A 0.4.3 travou em tela roxa sem PS; a 0.4.4 em tela preta com HEN; a 0.4.5 chegou à tela vermelha (vídeo/pacote OK no HEN) mas sem o bloco branco e sem PS/Start após minutos. A 0.4.6 ficou no vermelho sem bloco. A 0.4.7 corrige a causa na biblioteca (tiny3d/libfont compilados da fonte com stores de vértices alinhados; a lib pré-compilada do PS3DK gravava vértices com store de 8 bytes desalinhado no RSX) e mantém a escada: vermelho puro sem bloco (só vídeo), rosa com 1 bloco (primeiro quad), callback (amarelo, 2), controle (verde, 3), fonte (ciano, 4), capas (azul, 5), disco (roxo, 6) e log por último (laranja, 7), fora do caminho crítico (buffer em memória, sem fsync por linha), ~1 s por degrau, antes do loading com porcentagem e da tela de erro. Nenhuma versão foi homologada fisicamente ainda; esta página separa o que foi verificado em host do que exige o console.

| Verificação | Resultado |
| --- | --- |
| Hashes/tamanhos do PKG/ZIP 0.4.1 contra o diagnóstico | Conferem |
| Testes de host: PKGi e biblioteca com 100, 1000, 5000 e 10000 registros, ausente e corrompido | Aprovados |
| Site: build, testes, links e downloads da 0.4.1 | Aprovados |
| Mapa etapa→porcentagem e códigos BOL-BOOT (teste de host) | Aprovado |
| Testes host busca/capas e compilação PPU/PKG 0.5.4 (PARAM.SFO 04.14, sem capas embutidas) | Aprovado em build local; workflow na publicação |
| Abertura no PS3 físico: porcentagem sobe por etapa até 100%, tela de erro se houver aviso, controle, retorno ao XMB | Exige PS3 físico |
| GTA San Andreas do amigo e save | Não abrir/testar; deve permanecer intocado |

## Checklist físico mínimo

1. No perfil original, faça uma cópia verificável do save do GTA San Andreas (pendrive, quando a edição permitir). Se não houver cópia verificável, adie o teste.
2. Instale somente o PKG do Boladão (`BOLD00001`), sem alterar firmware, HEN/CFW ou configurações.
3. Abra o app e observe a escada de degraus coloridos (vermelho→laranja→amarelo→verde→ciano→azul→roxo, blocos 1 a 7, ~1 s cada) e depois a tela de carregamento: a porcentagem deve subir de 0% a 100% passando pelas etapas (vídeo, fonte, controle, instalados, bibliotecas, PKGi, favoritos/fila, menu), com nome e detalhe de cada uma. Se parar, fotografe a tela inteira com a porcentagem visível.
4. Se aparecer a tela de erro/aviso, fotografe o código `BOL-BOOT-NN` e pressione X para continuar. No menu, navegue com o direcional, L1/R1 e X. Saia com Start ou Círculo e confira o retorno ao XMB. Repita abrindo de novo.
5. Volte ao perfil original, abra o GTA San Andreas e confira que o save é reconhecido. Não compartilhe o save.
6. Se travar, o diagnóstico fica em `/dev_hdd0/game/BOLD00001/USRDIR/boot.log`. Rollback: reinstale o PKG da 0.4.2.

# Homologação da prévia 0.1

Na **0.1.1**, os três downloads oficiais do catálogo foram concluídos no navegador do PC. Os três arquivos foram conferidos por cabeçalho, tamanho, identificação e SHA-256. O PKG do aplicativo foi recompilado, extraído e conferido, incluindo o executável PowerPC e o PARAM.SFO 01.01. Testar a transferência da biblioteca nativa, abrir os jogos e verificar HEN/CFW ainda exige o console.

| Verificação | Resultado |
| --- | --- |
| Compilação PowerPC64, extração do PKG e SHA-256 | Aprovado no Windows |
| Catálogo inicial e validação dos metadados | Aprovado estruturalmente |
| Build estático, links internos, recursos, 404, sitemap e robots | Aprovado em testes automatizados |
| GitHub Actions, build estático e recompilação em Windows | Aprovados na [execução 3](https://github.com/gabrielgiovaninettiyankauskas-lab/ps3boladao/actions/runs/49686092880) |
| Site HTTPS publicado na Netlify | Aprovado na [implantação de produção](https://app.netlify.com/projects/ps3boladao/deploys/6b21df1ddd329b6b4831f87a) |
| Layout em 360×800, 390×844, 768×1024, 1366×768, 1920×1080 e 2560×1440 | Sem rolagem horizontal, botões cortados, imagens quebradas ou seções sobrepostas nos pontos medidos |
| Tutorial, FAQ, 404, sitemap, robots, redirecionamentos e console | Conferidos no site publicado, sem erros de console observados |
| PKG e ZIP no GitHub Releases | Links conferidos. O SHA-256 do PKG exibido pelo GitHub coincide com o arquivo local |
| Interface nativa, navegação por controle e 720p/1080p | Não testado em execução |
| Instalação HEN/CFW, internet do console e integração com XMB | Exige PS3 físico |
| Capas oficiais, segundo plano e atualização automática | Pendentes |

## Roteiro no seu PS3

1. Copie o PKG para um pendrive FAT32, ative o HEN se fizer parte da configuração e instale pelo Gerenciador de Pacotes.
2. Abra o app no menu Jogo. Confira se o tutorial cabe na tela e se L1, R1, X, Círculo e o direcional respondem.
3. Na Biblioteca, escolha um jogo independente. Acompanhe os bytes e o andamento na tela Downloads até concluir.
4. Volte ao XMB e procure o pacote no armazenamento interno pelo Gerenciador de Pacotes. Instale e abra o título.
5. Abra Meus jogos e Armazenamento. Compare os itens e o espaço livre com o XMB.
6. Inicie outro download e interrompa. Confira se a tela explica o que ocorreu. Teste a remoção apenas do arquivo parcial em Limpeza.
7. Se quiser testar a desinstalação, escolha apenas um dos jogos instalados para o teste. Use Triângulo → Excluir no item do menu Jogo.

Registre se o console usa HEN ou CFW, a versão do sistema, a resolução, o título testado e qualquer código exibido. Informe como repetir a falha, sem compartilhar dados de conta.
