# PS3 Boladão 0.5.6 para teste no console

## Instalar pelo pendrive

1. Copie `PS3_BOLADAO_0_5_6_preview.pkg` para a raiz de um pendrive em FAT32.
2. No PS3 com HEN já habilitado ou CFW compatível, abra **Jogo → Gerenciador de Pacotes → Instalar arquivos de pacote → Diretório padrão**. O nome da opção varia conforme o firmware.
3. Escolha **PS3 Boladão 0.5.6**. Se tiver a versão anterior do Boladão, instale por cima quando o XMB oferecer a opção.
4. Abra o Boladão. Entre em **Jogos do PKGi** e teste primeiro com um pacote pequeno de origem autorizada. O app lê o catálogo local do PKGi, se estiver presente.

## Baixar, instalar e jogar

- Abra a ficha do título e pressione **X** em **Baixar**. A aba Downloads exibe bytes recebidos, total conhecido, velocidade e tempo restante quando calculável.
- Use **Triângulo** para pausar e **X** para continuar. **Quadrado** cancela o item da fila durante o download, em pausa ou após falha e conserva o parcial. Um parcial que não puder ser retomado pode ser removido individualmente na aba **Limpeza**, mediante confirmação.
- Concluído o download, pressione **X** para preparar o PKG. Depois use **X** para voltar ao XMB e confirme a instalação em **Jogo → Gerenciador de Pacotes → Instalar arquivos de pacote → Armazenamento interno**. Compare o nome com o mostrado no Boladão.
- Reabra o Boladão. Em **Meus jogos**, pressione **Quadrado** para atualizar se necessário. Use **X** em **Jogar**. Se a abertura direta falhar para aquele título, abra-o pelo XMB.
- Quando houver outro item na fila, use **R2** em Downloads após o item atual estar pronto. Depois de reabrir o app, **X** continua a fila salva.

## Limites da prévia

- O Boladão usa o catálogo local do PKGi e transfere o PKG na sua própria tela. Aceita HTTPS e endereços HTTP do CDN legado da PlayStation. A disponibilidade depende do servidor. Instalação e ativação seguem o sistema. O app prefere português e inglês pela informação disponível no catálogo.
- O download ocorre enquanto o Boladão está aberto. A retomada exige um identificador forte do arquivo e uma resposta de intervalo coerente do servidor. O hash SHA-256 do catálogo é conferido quando fornecido. Nos demais casos, o app confere tamanho, cabeçalho e TITLE_ID.
- O XMB instala o pacote e controla o progresso. O Boladão informa o progresso da cópia do PKG separadamente. Pausar a instalação no XMB pelo Boladão fica indisponível.
- A abertura direta de jogos e a compatibilidade por firmware ainda precisam de teste no PS3. Capas dependem da disponibilidade da arte para o TITLE_ID e usam arte de reserva quando necessário.
- O Boladão bloqueia downloads e exportações para a instalação do GTA San Andreas conhecido e para identificadores já ocupados. O aplicativo lê o catálogo do PKGi e mantém downloads, fila e cache na sua própria pasta. A cópia para o XMB usa um nome exclusivo do Boladão em `/dev_hdd0/packages`.

## Voltar à 0.5.4

1. Use apenas o PKG anterior do **PS3 Boladão** com TITLE_ID `BOLD00001`. A pasta `rollback` do ZIP local, quando presente, contém a cópia 0.5.4 com SHA-256 conferido. O pacote também está no kit original.
2. Tente instalar por cima pelo Gerenciador de Pacotes. Se o firmware recusar uma versão anterior, mantenha a instalação atual até decidir como preservar os parciais e os favoritos do Boladão. Remover o Boladão pode excluir esses dados da pasta do próprio aplicativo.
