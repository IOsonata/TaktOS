#include <stddef.h>
void *memset(void *p, int c, size_t n) { unsigned char *d=p; while(n--) *d++=c; return p; }
void *memcpy(void *p, const void *s, size_t n) { unsigned char *d=p; const unsigned char *a=s; while(n--) *d++=*a++; return p; }
int memcmp(const void *p, const void *s, size_t n) { const unsigned char *a=p,*b=s; while(n--) { if(*a!=*b) return *a-*b; ++a; ++b; } return 0; }
size_t strlen(const char *p) { const char *s=p; while(*s) ++s; return s-p; }
int strcmp(const char *a, const char *b) { while(*a && *a==*b) { ++a; ++b; } return (unsigned char)*a-(unsigned char)*b; }
char *strncpy(char *d, const char *s, size_t n) { char *p=d; while(n && *s) { *p++=*s++; --n; } while(n--) *p++=0; return d; }
int strncmp(const char *a, const char *b, size_t n) { while (n--) { if (*a!=*b) return (unsigned char)*a-(unsigned char)*b; if (!*a) return 0; ++a; ++b; } return 0; }
