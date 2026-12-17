# 0.6.9 — prévia de encerramento seguro

Relato físico 0.6.8: PKG baixado e preparado, atalho webMAN indisponível, tela preta ao retornar ao XMB. Não está confirmado se houve reinício completo do console ou apenas renegociação HDMI.

- O atalho experimental webMAN fica desativado na tela de instalação; não há alteração de firmware, HEN ou CFW.
- Na tela PKG pronto, X registra a etapa. Use PS > Sair do jogo, depois Jogo > Gerenciador de Pacotes > Instalar arquivos PKG > Armazenamento interno. Quadrado não força saída. O usuário confirma a instalação nativa. Ao reabrir o Boladão, o jogo efetivamente instalado fica selecionado.
- A callback do tiny3d não encerra mais abruptamente o processo; solicita saída para o fluxo principal salvar fila e encerrar transferências.
- O loop deixa de desenhar novos frames após solicitação de saída; o encerramento do RSX usa um fence com prazo, sem aguardar indefinidamente.
- boot.previous.log conserva a sessão anterior, incluindo etapas de saída. Caminho /dev_hdd0/game/BOLD00001/USRDIR/boot.previous.log.
- O download, verificação, nomes, bibliotecas e proteção dos jogos existentes são os mesmos da 0.6.8.
- Teste no console imprescindível; esta alteração não comprova que a tela preta ou reinício tenham sido eliminados.
