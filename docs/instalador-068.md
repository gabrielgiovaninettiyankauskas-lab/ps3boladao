# 0.6.8 — instalação com menos etapas (prévia)

- Mantém catálogos, seleção, download e identificação de PKGs da 0.6.7.
- Na tela Downloads, ao terminar, prepara automaticamente o PKG no armazenamento interno, com progresso real e as mesmas verificações e reserva de espaço anteriores.
- X solicita ao webMAN MOD local (se detectado) o instalador nativo para o PKG específico, somente depois de voltar ao XMB. Atalho experimental: não instala webMAN nem muda configurações. Não remove o PKG. Quadrado abre o XMB manualmente; círculo permanece no Boladão. Se o atalho não funcionar, use Jogo > Gerenciador de Pacotes > Instalar arquivos PKG > Armazenamento interno.
- Após instalação no XMB, reabra o Boladão. Se o TITLE_ID for encontrado, a tela de instalados abre com o título selecionado. X solicita jogar. O sistema continua validando a licença; nenhum jogo é marcado como jogável só por ter sido baixado.
- Não altera o firmware, HEN, CFW, saves ou jogos existentes.
- Referência: https://github.com/aldostools/webMAN-MOD/wiki/Web-Commands (install_ps3 e play.ps3), código upstream script.h.
- Pendente: confirmar atalho webMAN, retorno XMB e lançamento no PS3 físico. Sem webMAN, use instalação manual. A confirmação da instalação continua responsabilidade do instalador nativo.
