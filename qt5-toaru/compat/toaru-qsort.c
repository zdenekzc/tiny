#include <stddef.h>
/* qsort replacement: ToaruOS libc qsort passes a copy of the pivot to the comparator;
   comparators that order equal keys by element address (Qt's qt_cmp_si) then see an
   inconsistent order and its quicksort recurses forever.  Heap sort compares only
   elements that are in the array. */
static void qs_swap (unsigned char * a, unsigned char * b, size_t n)
{
    while (n --) { unsigned char t = *a; *a ++ = *b; *b ++ = t; }
}

static void qs_sift (unsigned char * base, size_t start, size_t end, size_t size,
                     int (*cmp) (const void *, const void *))
{
    size_t root = start;
    for (;;)
    {
        size_t child = 2 * root + 1;
        if (child > end) break;
        if (child + 1 <= end &&
            cmp (base + child * size, base + (child + 1) * size) < 0) child ++;
        if (cmp (base + root * size, base + child * size) < 0)
        {
            qs_swap (base + root * size, base + child * size, size);
            root = child;
        }
        else break;
    }
}

static void qs_sort (unsigned char * base, size_t nmemb, size_t size,
                     int (*cmp) (const void *, const void *))
{
    if (nmemb < 2 || size == 0) return;
    size_t start = (nmemb - 2) / 2;
    for (;;)
    {
        qs_sift (base, start, nmemb - 1, size, cmp);
        if (start == 0) break;
        start --;
    }
    size_t end = nmemb - 1;
    while (end > 0)
    {
        qs_swap (base, base + end * size, size);
        end --;
        qs_sift (base, 0, end, size, cmp);
    }
}

void qsort (void * base, size_t nmemb, size_t size, int (*cmp) (const void *, const void *))
{
    qs_sort (base, nmemb, size, cmp);
}

/* the comparison context of qsort_r (QWS is a single process, no threads use qsort_r) */
static int (*qs_r_cmp) (const void *, const void *, void *);
static void * qs_r_arg;
static int qs_r_tramp (const void * a, const void * b)
{
    return qs_r_cmp (a, b, qs_r_arg);
}

void qsort_r (void * base, size_t nmemb, size_t size,
              int (*cmp) (const void *, const void *, void *), void * arg)
{
    qs_r_cmp = cmp;
    qs_r_arg = arg;
    qs_sort (base, nmemb, size, qs_r_tramp);
}
