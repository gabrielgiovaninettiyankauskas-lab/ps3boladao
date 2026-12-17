# PS3 Boladão 0.6.6 — verificação e diagnóstico
Base direta: 0.6.5 (a957ff6819a1c5be38a7600ebe931ec2e42e7518). A prévia anterior permanece publicada.

- Corrigida a preparação de um PKG exportado anteriormente: antes de mostrar o instalador XMB, confere tamanho, cabeçalho/ID e SHA-256 quando a origem fornece hash. O worker verifica o PKG sem travar o desenho da interface. A cópia temporária nova também tem cabeçalho e tamanho conferidos antes de publicar o nome amigável. Não substitui arquivos existentes nem instala automaticamente.
- O botão nos cartões reflete a transferência ativa (conectando, baixando, verificando, preparando, continuar, tentar novamente ou instalar); sem confundir bytes de download com progresso do instalador do sistema.
- Registro de mudanças, falhas, tentativas de jogar e encaminhamento explícito ao XMB em `/dev_hdd0/game/BOLD00001/USRDIR/operations.log`. O último evento aparece em Meu PS3, persiste entre reinícios em last-operation.txt. Registros só contêm ID, etapa, código, detalhe, bytes e horário, sem URLs de catálogo, dados da conta ou licenças. Histórico limitado a dois arquivos de aproximadamente 64 KiB.
- Ao retornar depois de solicitar instalação pelo XMB, verifica se o ID exato está na lista de instalados e registra detecção ou instalação não confirmada. Isso não é verificação de licença ou confirmação de execução. A porcentagem do instalador nativo continua no XMB, porque não há interface pública validada para lê-la dentro do Boladão.
- Capas: gravação temporária seguida de renomeação, não descarta cache válido em erro de escrita, nova tentativa após expiração de cache negativo para o título focalizado, correção de troca de ID da edição.
- Preservados o catálogo, fontes, filtros, fluxo PKGi local e proteções da versão 0.6.5; nenhuma nova fonte comercial verificada, sem alterações em HEN, CFW, firmware, jogos instalados ou saves.
- Testes: leitor PKGi, busca, estados da interface, diagnóstico (transições e texto sem informações privadas), URLs de capa, integridade/estrutura PKG, bibliotecas, site e compilação/inspeção por CI. Sem acesso físico ao console.

## Como verificar
1. Atualize por cima do aplicativo BOLD00001 sem desinstalar jogos. Confirme 0.6.6; teste Far Cry 4 instalado sem reinstalar.
2. Escolha título autorizado, X para baixar; teste pausa/retomada; ao completar prepare o PKG e confirme a saída ao XMB. Instale no gerenciador de pacotes.
3. Reabra o app, confira Meu PS3 e o botão Jogar. Se houver erro, fotografe a tela Meu PS3 e o código do XMB; se possível copie operations.log (somente arquivo do app).
4. Licenças continuam verificadas pelo PS3; não repita a instalação para corrigir licença. Se necessário use a versão 0.6.5 como recuperação. Não retire ou altere o GTA San Andreas/far Cry 4 ou seus saves.

