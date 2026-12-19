# PS3 Boladão 0.7.4 • prévia para teste físico

Base 0.7.3, acf4032292d03047a8d395f963d770d1005b634a. Mesmo BOLD00001, versão interna 04.34. Guarde o instalador anterior. Antes de atualizar, pause transferências, saia normalmente e faça cópia dos saves importantes. Instale só o PKG do Boladão no menu do PS3. Não é necessário apagar jogos ou alterar o sistema.

## Dois modos de download

- **X** continua a usar a transferência local com pausa, fila e retomada do Boladão. Ela para ao fechar o app.
- **R3** abre a ficha. Quando aparecer **SELECT Segundo plano**, use SELECT e depois X para solicitar uma tarefa nova ao gerenciador do PS3. Círculo volta sem confirmar. É uma opção experimental para PKGs individuais autorizados em endereços diretos /cdn/ de zeus.dl.playstation.net e ares.dl.playstation.net. Não transfere um parcial já iniciado. Evita enfileirar títulos já instalados e operações locais concorrentes. Para outro tipo de fonte, use o modo local.
- O app confere a resposta HTTP, tamanho, cabeçalho, ID e espaço para o pacote e a instalação. Reserva o tamanho do arquivo e publica um diretório novo apenas se estiver completo. A reserva pode ocupar vários GB antes de baixar o jogo. A tarefa não inclui dados de licença. A verificação integral do conteúdo transferido pelo PS3 e a instalação pertencem ao sistema. Não há verificação do SHA-256 final pelo Boladão nesse modo.
- **Tarefa salva** significa apenas que os arquivos foram criados. Saia, reinicie o console manualmente e abra **Rede > Gerenciamento de downloads**. Verifique se os bytes avançam antes de abrir um jogo de PS3 offline. Para pausar, retomar ou cancelar use o Triângulo nessa lista do sistema. Se não aparecer, não repita a operação. Registre o ID do título, espaço livre e a mensagem em Meu PS3. Não apague diretórios de sistema. A limpeza do app não toca nas tarefas do PS3.
- Não há processo do Boladão residente durante a partida. O PS3 pode pausar o download em jogos online, software PS2, reprodução de discos e outras operações. Disco e rede continuam sendo recursos compartilhados. Ao concluir, confira a coluna Jogo do XMB para instalar.

## Favoritos e abertura

Triângulo marca ou remove pela vitrine, resultados, ficha e Favoritos. Meus jogos também usa o botão quando o título é associado ao catálogo. Ao remover pela ficha em Favoritos, a lista recupera o foco. A atualização de favoritos e fila mantém uma cópia anterior para recuperação se a gravação for interrompida.

X ou START em JOGAR NO XMB mostra o nome e o ID do título instalado. Confirme a saída normal com X ou START e abra o título na coluna Jogo. Não há lançamento automático de títulos digitais pelo XMB. JOGAR mantém a rota local anterior para executáveis compatíveis. Nenhum plugin ou atalho de montagem é instalado.

## Limpeza

Escolha Downloads do Boladão, Instaladores do XMB ou Jogos instalados. X revisa o item. Círculo cancela. Para **um arquivo**, confira a pasta, o nome, o tamanho e o ID. Só o Triângulo na confirmação apaga. Não há exclusão em lote. A lista exibe até 256 itens por categoria, por tamanho para os arquivos. Quadrado atualiza.

- A pasta downloads do app pode conter o parcial, a preparação incompleta e o PKG local. Perde-se o progresso ao remover o parcial. Um pequeno arquivo de controle .resume pode permanecer e não representa o jogo.
- A pasta /dev_hdd0/packages pode ter outra cópia. A remoção de um instalador mantém a outra cópia e o jogo instalado. Sem cópia, uma reinstalação exigirá novo download. Não remova durante uma instalação. Arquivos de nome não reconhecido, pacotes inválidos, títulos protegidos e itens em uso podem não aparecer ou ficar bloqueados.
- A aba Jogos instalados mostra o título e orienta a saída para o XMB. Para desinstalar, selecione o ícone na coluna Jogo e use Triângulo > Excluir se oferecido. Confira o nome antes de confirmar e verifique se haverá perda de extras ou atualizações. Não entre no Utilitário de dados salvos. O app não remove árvores de instalação, saves, licenças nem dados do sistema. A lista não mede o tamanho instalado.

## Validação

Ensaios no computador com arquivos de teste, reserva esparsa maior que 4 GiB, campos binários da tarefa, duplicação, cancelamento, falha de espaço, backup, confirmação, seleção alterada, isolamento de cópias, controles e margens. A compilação PS3DK inclui inspeção por extração do pacote. A execução em console não foi medida. Testar a fila com um pacote pequeno autorizado antes de jogos grandes. Medir os bytes antes e depois de uma partida offline, verificar controles, retorno ao XMB, favoritos após reinício e remoção de um instalador descartável.

Referências de interoperabilidade: https://github.com/bucanero/pkgi-ps3/blob/master/source/pkgi_download.c e https://github.com/bucanero/pkgi-ps3/blob/master/include/pdb_data.h . Restrições do sistema: https://manuals.playstation.net/document/pb/ps3/current/background/background.html
