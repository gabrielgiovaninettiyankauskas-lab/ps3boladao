#ifndef BOLADAO_BOOT_PROGRESS_H
#define BOLADAO_BOOT_PROGRESS_H

#include <stdio.h>

/* Mapa honesto de progresso da abertura: cada etapa real do boot ocupa uma
   faixa fixa da barra. A porcentagem exibida nunca passa do fim da etapa
   atual e so chega a 100 quando a ultima etapa termina. */
#define BOOT_STAGES 8

static const unsigned boot_stage_start[BOOT_STAGES] = {0, 8, 16, 24, 38, 62, 84, 93};
static const unsigned boot_stage_end[BOOT_STAGES] = {8, 16, 24, 38, 62, 84, 93, 100};

static inline unsigned boot_percent(unsigned stage, unsigned done, unsigned total)
{
    if (stage >= BOOT_STAGES) return 100;
    const unsigned start = boot_stage_start[stage];
    const unsigned end = boot_stage_end[stage];
    if (!total) return start;
    if (done > total) done = total;
    return start + (end - start) * done / total;
}

static inline unsigned boot_stage_done_percent(unsigned stage)
{
    return stage >= BOOT_STAGES ? 100 : boot_stage_end[stage];
}

/* Codigos de aviso/erro da abertura: BOL-BOOT-NN, estaveis entre versoes
   para o usuario poder fotografar a tela e o boot.log bater com ela. */
enum {
    BOL_BOOT_VIDEO = 1,      /* tiny3d_Init falhou (sem como desenhar) */
    BOL_BOOT_FONT = 2,       /* textura da fonte indisponivel */
    BOL_BOOT_COVERS = 3,     /* textura das capas indisponivel */
    BOL_BOOT_PAD = 4,        /* ioPadInit falhou */
    BOL_BOOT_CALLBACK = 5,   /* callback do sistema nao registrou */
    BOL_BOOT_INSTALLED = 6,  /* lista de jogos instalados ilegivel */
    BOL_BOOT_LIBRARY = 7,    /* copia local de biblioteca corrompida */
    BOL_BOOT_PKGI_MEMORY = 8,/* sem memoria para o catalogo PKGi */
    BOL_BOOT_STORAGE = 9     /* espaco livre nao identificado */
};

static inline void boot_error_code(char *out, size_t capacity, unsigned code)
{
    snprintf(out, capacity, "BOL-BOOT-%02u", code);
}

#endif
