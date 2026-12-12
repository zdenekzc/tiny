#ifndef _EXECINFO_H
#ifdef __cplusplus
extern "C" {
#endif
#define _EXECINFO_H
int backtrace (void **, int);
char ** backtrace_symbols (void * const *, int);
void backtrace_symbols_fd (void * const *, int, int);
#endif

#ifdef __cplusplus
}
#endif
