# tiny3d + libfont vendorados (correção de alinhamento RSX)

Fonte: https://github.com/wargio/tiny3D, commit
`f4ff63944c2a3220860f26f51e1fa55c7690e6c9`
("Fix RSX vertex aligned stores (#19)", 2026-12-13), diretórios
`lib/include`, `lib/source`, `libfont/include` e `libfont/source`,
sem alterações exceto a adaptação de API abaixo. Os cabeçalhos de
copyright originais foram mantidos em cada arquivo; a licença é a do
projeto tiny3D/PSL1GHT.

## Por que vendorar

A `libtiny3d.a` pré-compilada do PS3DK v0.38.31 é anterior à correção
de alinhamento: em `put_vertex()` ela grava os vértices na memória
local do RSX (mapeada cache-inibida no PPU) com stores de 8 bytes
(`std`). Como o vértice com cor u32 tem stride de 20 bytes
(posição 16 + cor 4), a posição do segundo vértice cai no offset 20,
desalinhada para um store de 8 bytes — exceção de alinhamento no
hardware real. Sintoma observado no PS3 físico (HEN) em todas as
versões 0.4.1–0.4.6: só o `tiny3d_Clear` chega à TV; o primeiro frame
com quad/texto nunca é apresentado e o console congela.

A fonte corrigida grava cada valor com store volátil de 4 bytes
(`volatile float *`/`volatile u32 *` em `put_vertex()`), eliminando
os stores desalinhados. Por isso o build compila esta fonte com
`-mstrict-align` em vez de linkar `-ltiny3d`/`-lfont3d` do SDK.

## Adaptação local

Os headers do PS3DK v0.38.31 declaram `gcmGetControlRegister(void)`,
enquanto o upstream chama `gcmGetControlRegister(context)`. As quatro
chamadas (três em `source/tiny3d.c`, uma em `source/glue.c`) foram
adaptadas para a assinatura do SDK. Nenhuma outra alteração.
