# PS3 Boladão 0.6.5 — recuperação funcional (candidato)

Base: previa-064, commit de1e82d5f7f79b914350782b1836d86c6e7eff36.
Backup: versão 0.6.4 mantida no GitHub e Netlify; PKG anterior SHA-256
cea75c65785c8826abee3f3df6d478a7cd278af7f35787b20763b788bb8a1ef7.
Não apague jogos, não altere firmware/HEN/CFW ou saves para atualizar.

## Auditoria
- 0.5.7: usuário relatou Far Cry 4 funcionando no PS3 físico; também registrou instalação concluída de Far Cry 3 NPUB30825, mas execução recusada por licença. Download/PKG válido não equivale a licença.
- 0.5.8: máscara de URLs para registros sem indicação explícita de ausência de RAP reduziu drasticamente os candidatos. Informação de RAP não comprova autorização.
- 0.5.9–0.6.2: fichas públicas, fontes homebrew e capas adicionadas; fichas de referência não são links de download. PS1/PS2 locais só aparecem quando os dados de catálogo correspondentes existem no console.
- 0.6.3–0.6.4: separação dos estados, exportação legível com recuperação de nomes antigos, confirmação XMB e filtro voluntário; fluxo de X ainda exigia entrar na ficha, e a capa podia interromper a ação.
- 0.6.5: lê endereços do PKGi já configurado no console, sem importar novas bases comerciais nem lidar com chaves de licença. Confirmação explícita da edição antes de baixar ou preparar pacote local; PS3 continua validando licença. X executa a ação do cartão; R3 abre detalhes e versões; L2/R2 muda plataforma; Quadrado pesquisa. Ação aguarda a parada de uma capa concorrente sem exigir novo X. Fila retém ID exato. Pacotes baixados de outras versões são procurados antes de iniciar novo download. Exportação concluída abre confirmação de instruções XMB, não sai automaticamente. Nome de pacote antigo é reutilizado, sem sobrescrita.
- A edição NPUB30825 tem aviso do erro relatado. NPUB31470 (Far Cry 4) tem indicação de relato físico somente quando instalado. Isso não garante outras edições ou consoles.
- Idiomas indicados pelo catálogo são estimativas; áudio/legendas não confirmados. Capas usam cache anterior e cadeia de IDs regionais/disco; falta homologar na rede do PS3.

## Investigação das fontes
PKGi oficial: https://github.com/bucanero/pkgi-ps3 — modo direto e background pelo gerenciador interno; filas de background demandam reiniciar segundo documentação. Não foi identificada interface pública suportada para controlar outra instância do PKGi e ler progresso dentro do Boladão. Mantido o downloader interno que lê a biblioteca local e entrega o PKG ao instalador nativo no XMB. Não altera PKGi, licenças nem sistema.
Brewology/PS3 World: snapshots existentes preservados. GameDB e metadados retro são referências, não distribuidores de jogos comerciais.
Investigação adicional: https://github.com/utkuhalis/ps3-homebrew/releases/tag/v2.0.0 — original MIT Basic Water, PKG 2.467.184 bytes obtido e SHA-256 bf0980ceee937b973d54762757ed14f4b1c306d9d285c3cf3b97246f10e88c1b confirmado. Cabeçalho declara BASICWTR (8 caracteres), não passa no requisito atual de ID com 9 caracteres. Não incluído até confirmação do identificador e compatibilidade. Nenhuma fonte autorizada adicional confirmada para os títulos comerciais solicitados; continuam pesquisáveis e candidatos se houver pacote na biblioteca local. Zuko não tem integração pública validada.
 
## Instalação e teste físico
Atualize apenas BOLD00001 por cima, usando o PKG desta versão conferido por SHA. Abra Boladão e confirme 0.6.5. Primeiro veja Far Cry 4 e GTA San Andreas (não reinstale). Teste um pacote autorizado ainda não instalado: X em Baixar, confirme edição, confirme progresso real e pausa/retomada, X em Instalar, confira instruções; só saia mediante confirmação; instale pelo Gerenciador de Pacotes, reabra e veja Jogar. Não se deve apagar pacotes antigos automaticamente. Se o PS3 pedir renovação de licença, não repita a instalação: valide a aquisição e ativação oficiais da edição. PS1/PS2: teste apenas clássicos compatíveis disponíveis e autorizados na sua configuração; o lançamento pode exigir XMB.
CI verifica leitor de catálogo, busca, URLs de capas, ajuste de texto, inicialização, estados, layout de PKGs, bibliotecas, site, compilação e inspeção do instalador; resultados no workflow. Nenhum teste de console desta build foi realizado pelo ambiente. Download real, pausa, XMB, licenças, compatibilidade e jogo físico ainda exigem homologação. Não é uma versão final 100% validada.
