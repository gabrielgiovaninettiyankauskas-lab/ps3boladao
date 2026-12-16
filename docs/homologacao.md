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
