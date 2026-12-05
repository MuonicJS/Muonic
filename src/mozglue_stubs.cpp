#include <cstdlib>
#include <cstring>
#include <cstdio>

extern "C" {
    void* moz_xmalloc(size_t size) {
        void* p = malloc(size ? size : 1);
        if (!p && size > 0) abort();
        return p;
    }
    void* moz_xcalloc(size_t nmemb, size_t size) {
        void* p = calloc(nmemb ? nmemb : 1, size ? size : 1);
        if (!p && nmemb > 0 && size > 0) abort();
        return p;
    }
    void* moz_xrealloc(void* ptr, size_t size) {
        void* p = realloc(ptr, size ? size : 1);
        if (!p && size > 0) abort();
        return p;
    }
    void moz_xfree(void* ptr) {
        free(ptr);
    }
    char* moz_xstrdup(const char* str) {
        char* p = strdup(str);
        if (!p) abort();
        return p;
    }
    char* moz_xstrndup(const char* str, size_t n) {
        char* p = strndup(str, n);
        if (!p) abort();
        return p;
    }
}
