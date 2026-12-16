# Revisão de segurança da prévia 0.1

- O PKG foi extraído e os arquivos extraídos foram comparados com o conteúdo esperado. SHA-256: `3bbfa63445dd8fd12a14eb5347fe5573b5b60778f3913693278786644ce16d86`.
- O catálogo inicial valida identificadores, tamanhos e URLs. Os downloads usam HTTPS e restringem redirecionamentos aos domínios autorizados pelo código.
- O downloader limita tamanhos, verifica a estrutura do cabeçalho, o comprimento e o identificador do título, escreve em arquivo parcial e só renomeia no fim. O catálogo registra os SHA-256 dos três PKGs baixados em um computador para conferência externa. A prévia ainda não compara o SHA-256 durante o download no PS3.
- A limpeza nativa usa nomes do catálogo e confirma a exclusão dos arquivos .part. A desinstalação de jogos já instalados passa pelo XMB.
- O site usa HTML e CSS estáticos, sem scripts externos, telemetria incluída ou dependências npm de produção. A configuração Netlify define CSP, proteção contra framing, política de referência, HTTPS estrito e cache.
- A compilação usa um ZIP do SDK com SHA-256 verificado. O CI pode recompilar em Windows a partir da mesma versão. A dependência Python Pillow gera arquivos gráficos no build.

A inspeção é do código e dos artefatos locais. Falhas de rede e certificados no firmware, integração com o XMB, compatibilidade e preservação de saves durante um fluxo real exigem homologação física. Não há garantia de segurança absoluta.
