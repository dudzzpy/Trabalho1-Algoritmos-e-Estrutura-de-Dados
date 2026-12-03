/* tempo.h - Cronometro de alta resolucao (POSIX: clock_gettime; Windows: QueryPerformanceCounter). */
#ifndef TEMPO_H
#define TEMPO_H

#include <stdint.h>

/* Relogio monotonico, em nanossegundos. Use a diferenca entre duas chamadas. */
int64_t tempo_ns(void);

#endif
