#ifndef PERFUPD_H
#define PERFUPD_H
// Nuvio Clean Legacy: which part of the frame's update step was slowest (the owner's lag on Home
// and the details page, 19/12/2026: upd = 110-180 ms). perfupd_inicio at the start of the update;
// perfupd_marca("name") after each part (the time since the previous mark is that part's);
// perfupd_pior gives the slowest part of the last finished update.
void perfupd_inicio(void);
void perfupd_marca(const char *nome);
void perfupd_fim(void);
const char *perfupd_pior(double *ms);
// The pure part, tested: keep the slowest (name, ms) of a frame.
typedef struct { const char *nome; double ms; } PerfParte;
void perfupd_somar(PerfParte *pior, const char *nome, double ms);
#endif
