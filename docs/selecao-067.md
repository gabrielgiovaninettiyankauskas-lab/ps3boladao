# PS3 Boladão 0.6.7 — seleção e fluxo direto
Base: 0.6.6 (84cac308284dcc147eef487cb73b071e63f0172f). As versões anteriores permanecem publicadas.

## Far Cry 4 e o que foi recuperado
A 0.5.7 corrigiu a leitura de PKG grande usando cellFsStat de 64 bits, retomada e verificação de cabeçalho. Comparação com transfer.c atual confirma que essas rotinas permanecem na 0.6.6/0.6.7. Far Cry 4 NPUB31470 foi relatado como jogável no console do usuário. O PKG da edição americana está identificado em https://gamefaqs.gamespot.com/ps3/795266-far-cry-4/data. Não há evidência de uma variante do downloader que dispense a validação de licenças. A licença continua decisão do PS3, não da interface.

## Alterações
- Removida a confirmação redundante por pacote "Tenho licença e continuar". X executa a ação da interface diretamente sobre o catálogo configurado pelo usuário, que deve conter apenas conteúdo autorizado. Sem alteração de licenças/RAP/RIF, sem importar novas fontes comerciais, sem prometer execução.
- A seleção inicial PS3 usa a indicação explícita existente nos metadados do PKGi, como nas versões com aproximadamente 400 candidatos, mais títulos instalados e fontes importadas. A indicação é só um filtro de apresentação, NÃO prova de autorização, licença ou funcionamento. SELECT alterna entre seleção sugerida e catálogo local completo (exceto edições com erro relatado). A quantidade real depende da biblioteca do console. PS1/PS2 mantêm entradas da biblioteca e a seleção por URL, sem o filtro adicional PS3; referência pública continua acessível.
- Edições NPUB30702 (GTA IV, https://www.gametdb.com/PS3/NPUB30702) e NPUB30825 (Far Cry 3), associadas aos erros relatados pelo usuário, não aparecem na vitrine nem são reenviadas automaticamente pela fila. Permanecem consultáveis na referência; não se apagam arquivos ou instalados. Se a licença regular for recuperada, o usuário pode abrir o título instalado pelo XMB. O bloqueio local não afirma que as edições falhem em todos os consoles. Outras edições não são presumidas funcionais nem baixadas para contornar licenciamento.
- Far Cry 4 instalado continua com JOGAR e identificação de relato físico. Nenhum título é marcado como testado somente por ter URL.
- Preservados diagnóstico e verificação antes do XMB da 0.6.6, nomes legíveis, fila e arquivos, cache, proteções de títulos existentes, saves, firmware, HEN/CFW.

## Homologação
CI testa leitor, busca, filtros de candidatos e IDs relatados, estados, diagnóstico, layout de PKG, bibliotecas e site, compila e inspeciona PKG. Sem teste físico da 0.6.7. Instale por cima apenas BOLD00001. Confira Far Cry 4 como JOGAR (não reinstale), teste um título autorizado por plataforma se disponível, compare contagens usando SELECT e veja Meu PS3 caso ocorra erro. XMB ainda realiza instalação e validação de licença. Uma atualização de interface não cria licença válida. Não apague jogos nem saves.
