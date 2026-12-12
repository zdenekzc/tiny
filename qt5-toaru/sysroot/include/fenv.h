#ifndef _FENV_H
#ifdef __cplusplus
extern "C" {
#endif
#define _FENV_H
typedef int fenv_t;
typedef int fexcept_t;
#define FE_TONEAREST 0
#define FE_UPWARD 1
#define FE_DOWNWARD 2
#define FE_TOWARDZERO 3
#define FE_ALL_EXCEPT 0
#define FE_INVALID 1
#define FE_DIVBYZERO 4
#define FE_OVERFLOW 8
#define FE_UNDERFLOW 16
#define FE_INEXACT 32
extern int fegetenv (fenv_t *);
extern int fesetenv (const fenv_t *);
extern int feholdexcept (fenv_t *);
extern int feupdateenv (const fenv_t *);
extern int fegetround (void);
extern int fesetround (int);
extern int feclearexcept (int);
extern int fetestexcept (int);
extern int feraiseexcept (int);
#endif

#ifdef __cplusplus
}
#endif
