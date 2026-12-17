# PS3 Boladão 0.5.9 — prévia de biblioteca PS1 / PS2 / PS3

Base preservada: 0.5.8, com o fluxo de download, verificação, preparação do PKG,
instalação pelo XMB e pausa/retomada. Não há modificações de firmware, licenças,
saves, jogos existentes ou limpeza automática. Mesmo TITLE_ID do Boladão.
Instalação da atualização por cima da anterior; mantenha a versão 0.5.8 para retorno.

## Catálogo
A vitrine começa em PS3. L2/R2 troca a plataforma; busca e contagens são por
plataforma. Favoritos continuam globais. Contagens são de candidatos únicos após
o filtro conservador da 0.5.8, não de jogos comprovadamente executáveis.

Lê, em somente leitura, pkgi_games.txt e pkgi.txt já existentes, além dos arquivos
opcionais pkgi_ps1.txt, pkgi_ps2.txt, pkgi_ps3.txt no mesmo diretório encontrado
pelo Boladão, com o mesmo layout descrito em dbformat.txt. Esses arquivos
adicionais são um formato de importação do Boladão, não uma API oficial do PKGi.
Uma coluna platform/console/system ou um marcador explícito PS1/PSX/PS2/PS3
no nome identifica a geração; sem informação, mantém a classificação PS3
legada. Classificações contraditórias são descartadas.
Os arquivos precisam ser catálogos de PKG autorizado; não há importação de ISO,
geração de licença ou conversão de jogos. O catálogo ZukoStore não foi fornecido
e não é integrado automaticamente. Sem arquivo válido, as abas podem estar vazias.
Limite total: 8192 registros antes da deduplicação; o app sinaliza quando atingido.
Agrupa regiões por nome normalizado e plataforma; preserva variantes.
Não garante unir todos os nomes traduzidos ou grafias diferentes.

## Capas
Mantém cache PS3 existente, reduz espera para buscar os cards visíveis,
corrige ampliação nas bordas e proporção da textura dos cards.
Aceita também PNG autorizado (até 512x512, 512 KiB) em
/dev_hdd0/game/BOLD00001/USRDIR/covers/TITLE_ID.png, inclusive PS1/PS2.
Ícone do título instalado e capa gerada são alternativas; não inventa capa.
PS1/PS2 não consultam o endereço de capas PS3 por falta de mapeamento confiável.

## Limitações
RAP not Required é indicação da fonte; não confirma licença, gratuidade ou
compatibilidade física. GTA IV/V somente aparecerão se estiverem na lista e
satisfizerem o filtro. Nenhuma promessa de execução sem teste no console.
PS1/PS2 clássicos devem ser iniciados pelo XMB; o detector existente de
EBOOT.BIN pode não identificar todas as modalidades de clássicos.
A instalação continua no XMB, sem progresso simulado nem pausa de instalação.
Não reinstale o GTA San Andreas nem apague saves. Preserve seus jogos e arquivos.
